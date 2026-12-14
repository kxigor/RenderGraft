#pragma once

#include <rgf/render/qt/drawing_types.hpp>
#include <rgf/render/qt/raster_canvas.hpp>

namespace integrations::telegram {

void DrawRasterMarker(const rgf::render::qt::RasterCanvas& canvas,
                      const rgf::render::qt::RectF& bounds) noexcept;

}  // namespace integrations::telegram
