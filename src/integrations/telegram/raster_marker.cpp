#include <cstdint>
#include <integrations/telegram/raster_marker.hpp>

namespace integrations::telegram {

void DrawRasterMarker(const rgf::qt::RasterCanvas& canvas,
                      const rgf::qt::RectF& bounds) noexcept {
  constexpr double kPadding{2.0};
  constexpr std::uint16_t kMaximumChannel{0xffff};
  constexpr rgf::qt::Color kMarkerColor{.spec = 1,
                                        .alpha = kMaximumChannel,
                                        .red = 0xa0a0,
                                        .green = 0x2020,
                                        .blue = 0xf0f0,
                                        .padding = 0};
  const rgf::qt::RectF kRectangle{.x = bounds.x - kPadding,
                                  .y = bounds.y - kPadding,
                                  .width = bounds.width + (2.0 * kPadding),
                                  .height = bounds.height + (2.0 * kPadding)};
  canvas.FillRect(kRectangle, kMarkerColor);
}

}  // namespace integrations::telegram
