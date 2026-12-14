#pragma once

#include <array>
#include <rgf/render/qt/internal/raster_layout.hpp>
#include <rgf/render/qt/raster_canvas.hpp>

namespace rgf::render::qt {

class RasterTextHook {
 public:
  using AfterTextCallback = void (*)(const RasterCanvas& canvas,
                                     const RectF& bounds) noexcept;

  RasterTextHook(Painter& painter, GetPaintEngineFn getPaintEngine,
                 void** rasterVtable, AfterTextCallback afterText) noexcept;

  RasterTextHook(const RasterTextHook&) = delete;
  RasterTextHook& operator=(const RasterTextHook&) = delete;

  RasterTextHook(RasterTextHook&&) = delete;
  RasterTextHook& operator=(RasterTextHook&&) = delete;

  ~RasterTextHook();

 private:
  [[nodiscard]] static const RasterTextHook*& Current() noexcept;
  [[nodiscard]] static const RasterTextHook& Owner(
      const PaintEngine& engine) noexcept;

  static void DrawTextItem(PaintEngine* engine, const PointF& position,
                           const internal::TextItem& item) noexcept;

  PaintEngine* const kEngine_;
  void** const kOriginalTable_;
  const internal::DrawTextItemFn kOriginalDraw_;
  const FillColorFn kFillColor_;
  const AfterTextCallback kAfterText_;
  const RasterTextHook* const kPrevious_;
  std::array<void*, internal::kRasterVirtualCount + 1> table_;
};

}  // namespace rgf::render::qt
