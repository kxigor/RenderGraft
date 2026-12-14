#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <rgf/core/cast.hpp>
#include <rgf/render/qt/raster_image_hook.hpp>
#include <span>

namespace rgf::render::qt {

namespace {

[[nodiscard]] std::array<void*, internal::kRasterVirtualCount + 1> CloneTable(
    void** table) noexcept {
  if (table == nullptr) {
    return {};
  }
  std::array<void*, internal::kRasterVirtualCount + 1> result{};
  std::ranges::copy(std::span{table - 1, result.size()}, result.begin());
  return result;
}

[[nodiscard]] internal::RectF ImageBounds(
    const internal::PointF& position, const internal::Image& image) noexcept {
  if (image.data == nullptr) {
    return {};
  }
  const double kRatio{image.data->devicePixelRatio};
  if (!std::isfinite(kRatio) || kRatio <= 0.0) {
    return {};
  }
  return {.x = position.x,
          .y = position.y,
          .width = static_cast<double>(image.data->width) / kRatio,
          .height = static_cast<double>(image.data->height) / kRatio};
}

[[nodiscard]] internal::RectF PixmapBounds(
    const internal::PointF& position, const internal::Pixmap& pixmap) noexcept {
  if (pixmap.data == nullptr) {
    return {};
  }
  const double kRatio{core::PointerCast<internal::PixmapDevicePixelRatioFn>(
      pixmap.data->vtable[internal::kPixmapDevicePixelRatioSlot])(pixmap.data)};
  if (!std::isfinite(kRatio) || kRatio <= 0.0) {
    return {};
  }
  return {.x = position.x,
          .y = position.y,
          .width = static_cast<double>(pixmap.data->width) / kRatio,
          .height = static_cast<double>(pixmap.data->height) / kRatio};
}

}  // namespace

RasterImageHook::RasterImageHook(internal::PaintEngine* engine,
                                 void** rasterVtable,
                                 ImageCallback onImage) noexcept
    : kEngine_{FindEngine(engine, rasterVtable, onImage)},
      kOriginalTable_{kEngine_ != nullptr ? kEngine_->vtable : nullptr},
      kCanonicalTable_{rasterVtable},
      kFillColor_{kEngine_ != nullptr
                      ? core::PointerCast<internal::FillColorFn>(
                            kCanonicalTable_[internal::kFillColorSlot])
                      : nullptr},
      kOnImage_{onImage},
      kPrevious_{Current()},
      table_{CloneTable(kOriginalTable_)} {
  if (!IsActive()) {
    return;
  }
  std::get<internal::kDrawPixmapRectSlot + 1>(table_) =
      core::PointerCast<void*>(&DrawPixmapRect);
  std::get<internal::kDrawTiledPixmapSlot + 1>(table_) =
      core::PointerCast<void*>(&DrawTiledPixmap);
  std::get<internal::kDrawImageRectSlot + 1>(table_) =
      core::PointerCast<void*>(&DrawImageRect);
  std::get<internal::kDrawPixmapPointSlot + 1>(table_) =
      core::PointerCast<void*>(&DrawPixmapPoint);
  std::get<internal::kDrawImagePointSlot + 1>(table_) =
      core::PointerCast<void*>(&DrawImagePoint);
  Current() = this;
  kEngine_->vtable = table_.data() + 1;
}

RasterImageHook::~RasterImageHook() {
  if (!IsActive()) {
    return;
  }
  kEngine_->vtable = kOriginalTable_;
  Current() = kPrevious_;
}

bool RasterImageHook::IsActive() const noexcept { return kEngine_ != nullptr; }

bool RasterImageHook::IsInstalledOn(
    const internal::PaintEngine& engine) noexcept {
  for (const auto* hook{Current()}; hook != nullptr; hook = hook->kPrevious_) {
    if (hook->kEngine_ == &engine && engine.vtable == hook->table_.data() + 1) {
      return true;
    }
  }
  return false;
}

internal::PaintEngine* RasterImageHook::FindEngine(
    internal::PaintEngine* engine, void** rasterVtable,
    ImageCallback onImage) noexcept {
  if (engine == nullptr || rasterVtable == nullptr || onImage == nullptr) {
    return nullptr;
  }
  if (engine->vtable == rasterVtable || IsInstalledOn(*engine)) {
    return engine;
  }
  return nullptr;
}

const RasterImageHook*& RasterImageHook::Current() noexcept {
  thread_local const RasterImageHook* hook{nullptr};
  return hook;
}

const RasterImageHook& RasterImageHook::Owner(
    const internal::PaintEngine& engine) noexcept {
  for (const auto* hook{Current()}; hook != nullptr; hook = hook->kPrevious_) {
    if (hook->kEngine_ == &engine) {
      return *hook;
    }
  }
  std::terminate();
}

void RasterImageHook::DrawPixmapRect(internal::PaintEngine* engine,
                                     const internal::RectF& rectangle,
                                     const internal::Pixmap& pixmap,
                                     const internal::RectF& source) noexcept {
  const auto& hook{Owner(*engine)};
  if (!hook.Handle(rectangle)) {
    core::PointerCast<internal::DrawPixmapRectFn>(
        hook.kCanonicalTable_[internal::kDrawPixmapRectSlot])(engine, rectangle,
                                                              pixmap, source);
  }
}

void RasterImageHook::DrawTiledPixmap(internal::PaintEngine* engine,
                                      const internal::RectF& rectangle,
                                      const internal::Pixmap& pixmap,
                                      const internal::PointF& source) noexcept {
  const auto& hook{Owner(*engine)};
  if (!hook.Handle(rectangle)) {
    core::PointerCast<internal::DrawTiledPixmapFn>(
        hook.kCanonicalTable_[internal::kDrawTiledPixmapSlot])(
        engine, rectangle, pixmap, source);
  }
}

void RasterImageHook::DrawImageRect(internal::PaintEngine* engine,
                                    const internal::RectF& rectangle,
                                    const internal::Image& image,
                                    const internal::RectF& source,
                                    std::int32_t flags) noexcept {
  const auto& hook{Owner(*engine)};
  if (!hook.Handle(rectangle)) {
    core::PointerCast<internal::DrawImageRectFn>(
        hook.kCanonicalTable_[internal::kDrawImageRectSlot])(
        engine, rectangle, image, source, flags);
  }
}

void RasterImageHook::DrawPixmapPoint(internal::PaintEngine* engine,
                                      const internal::PointF& position,
                                      const internal::Pixmap& pixmap) noexcept {
  const auto& hook{Owner(*engine)};
  if (!hook.Handle(PixmapBounds(position, pixmap))) {
    core::PointerCast<internal::DrawPixmapPointFn>(
        hook.kCanonicalTable_[internal::kDrawPixmapPointSlot])(engine, position,
                                                               pixmap);
  }
}

void RasterImageHook::DrawImagePoint(internal::PaintEngine* engine,
                                     const internal::PointF& position,
                                     const internal::Image& image) noexcept {
  const auto& hook{Owner(*engine)};
  if (!hook.Handle(ImageBounds(position, image))) {
    core::PointerCast<internal::DrawImagePointFn>(
        hook.kCanonicalTable_[internal::kDrawImagePointSlot])(engine, position,
                                                              image);
  }
}

bool RasterImageHook::Handle(const internal::RectF& bounds) const noexcept {
  if (!std::isfinite(bounds.x) || !std::isfinite(bounds.y) ||
      !std::isfinite(bounds.width) || !std::isfinite(bounds.height) ||
      bounds.width <= 0.0 || bounds.height <= 0.0) {
    return false;
  }
  const RasterCanvas kCanvas{*kEngine_, kFillColor_};
  return kOnImage_(kCanvas, bounds);
}

}  // namespace rgf::render::qt
