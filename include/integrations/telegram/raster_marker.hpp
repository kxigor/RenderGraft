#pragma once

#include <rgf/qt/drawing_types.hpp>
#include <rgf/qt/raster_canvas.hpp>

namespace integrations::telegram {

void DrawRasterMarker(const rgf::qt::RasterCanvas& canvas,
                      const rgf::qt::RectF& bounds) noexcept;

}  // namespace integrations::telegram
