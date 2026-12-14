#pragma once

#include <rgf/qt/drawing_types.hpp>
#include <rgf/qt/raster_canvas.hpp>

namespace rgf::integrations::telegram {

void DrawRasterMarker(const qt::RasterCanvas& canvas,
                      const qt::RectF& bounds) noexcept;

}  // namespace rgf::integrations::telegram
