#pragma once

#include <array>
#include <cstdint>
#include <rgf/render/qt/internal/raster_layout.hpp>
#include <rgf/render/qt/raster_canvas.hpp>

namespace rgf::render::qt {

class RasterImageHook {
 public:
  using ImageCallback = bool (*)(const RasterCanvas& canvas,
                                 const RectF& bounds) noexcept;

  RasterImageHook(PaintEngine* engine, void** rasterVtable,
                  ImageCallback onImage) noexcept;

  RasterImageHook(const RasterImageHook&) = delete;
  RasterImageHook& operator=(const RasterImageHook&) = delete;
  RasterImageHook(RasterImageHook&&) = delete;
  RasterImageHook& operator=(RasterImageHook&&) = delete;

  ~RasterImageHook();

  [[nodiscard]] bool IsActive() const noexcept;
  [[nodiscard]] static bool IsInstalledOn(const PaintEngine& engine) noexcept;

 private:
  [[nodiscard]] static PaintEngine* FindEngine(PaintEngine* engine,
                                               void** rasterVtable,
                                               ImageCallback onImage) noexcept;
  [[nodiscard]] static const RasterImageHook*& Current() noexcept;
  [[nodiscard]] static const RasterImageHook& Owner(
      const PaintEngine& engine) noexcept;

  static void DrawPixmapRect(PaintEngine* engine, const RectF& rectangle,
                             const internal::Pixmap& pixmap,
                             const RectF& source) noexcept;
  static void DrawTiledPixmap(PaintEngine* engine, const RectF& rectangle,
                              const internal::Pixmap& pixmap,
                              const PointF& source) noexcept;
  static void DrawImageRect(PaintEngine* engine, const RectF& rectangle,
                            const internal::Image& image, const RectF& source,
                            std::int32_t flags) noexcept;
  static void DrawPixmapPoint(PaintEngine* engine, const PointF& position,
                              const internal::Pixmap& pixmap) noexcept;
  static void DrawImagePoint(PaintEngine* engine, const PointF& position,
                             const internal::Image& image) noexcept;

  [[nodiscard]] bool Handle(const RectF& bounds) const noexcept;

  PaintEngine* const kEngine_;
  void** const kOriginalTable_;
  void* const* const kCanonicalTable_;
  const FillColorFn kFillColor_;
  const ImageCallback kOnImage_;
  const RasterImageHook* const kPrevious_;
  std::array<void*, internal::kRasterVirtualCount + 1> table_;
};

}  // namespace rgf::render::qt
