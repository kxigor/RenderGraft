#include <rgf/render/qt/raster_canvas.hpp>

namespace rgf::render::qt {

RasterCanvas::RasterCanvas(internal::PaintEngine& engine,
                           internal::FillColorFn fillColor) noexcept
    : kEngine_{engine}, kFillColor_{fillColor} {}

void RasterCanvas::FillRect(const RectF& rectangle,
                            const Color& color) const noexcept {
  kFillColor_(&kEngine_, rectangle, color);
}

}  // namespace rgf::render::qt
