#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <integrations/telegram/raster_marker.hpp>
#include <rgf/core/cast.hpp>
#include <rgf/render/qt/internal/raster_layout.hpp>
#include <rgf/render/qt/raster_text_hook.hpp>
#include <support/qt/painter.hpp>
#include <support/qt/text_run.hpp>
#include <vector>

namespace {

namespace qt = rgf::render::qt;
using rgf::test::GetPaintEngine;
using Table = std::array<void*, qt::internal::kRasterVirtualCount + 1>;

enum class Event : std::uint8_t { Text, Marker };

struct ProbeEngine : qt::PaintEngine {
  explicit ProbeEngine(void** table) : PaintEngine{table} {}

  std::vector<Event> events;
  qt::RectF markerRectangle{};
  qt::Color markerColor{};
};

void OriginalDraw(qt::PaintEngine* engine, const qt::PointF& /*position*/,
                  const qt::internal::TextItem& /*item*/) {
  // Test callbacks only receive ProbeEngine instances.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
  auto* probe{static_cast<ProbeEngine*>(engine)};
  probe->events.push_back(Event::Text);
}

void FillColor(qt::PaintEngine* engine, const qt::RectF& rectangle,
               const qt::Color& color) {
  // Test callbacks only receive ProbeEngine instances.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
  auto* probe{static_cast<ProbeEngine*>(engine)};
  probe->markerRectangle = rectangle;
  probe->markerColor = color;
  probe->events.push_back(Event::Marker);
}

}  // namespace

TEST(RasterMarkerUnit, CoversTheTextRunWithOpaquePurpleAfterDrawing) {
  Table table{};
  table[qt::kDrawTextItemSlot + 1] =
      rgf::core::PointerCast<void*>(&OriginalDraw);
  table[qt::kFillColorSlot + 1] = rgf::core::PointerCast<void*>(&FillColor);
  ProbeEngine engine{table.data() + 1};
  qt::Painter painter{.engine = &engine};
  const rgf::test::TextRun kTextRun{rgf::test::kSampleText};
  const qt::RasterTextHook kHook{painter, &GetPaintEngine, table.data() + 1,
                                 &integrations::telegram::DrawRasterMarker};

  rgf::core::PointerCast<qt::internal::DrawTextItemFn>(
      engine.vtable[qt::kDrawTextItemSlot])(&engine, kTextRun.position,
                                            kTextRun.item);

  EXPECT_EQ(engine.events, (std::vector{Event::Text, Event::Marker}));
  EXPECT_DOUBLE_EQ(engine.markerRectangle.x, 18.0);
  EXPECT_DOUBLE_EQ(engine.markerRectangle.y, 14.75);
  EXPECT_DOUBLE_EQ(engine.markerRectangle.width, 91.75);
  EXPECT_DOUBLE_EQ(engine.markerRectangle.height, 20.75);
  EXPECT_EQ(engine.markerColor.spec, 1);
  EXPECT_EQ(engine.markerColor.alpha, 0xffff);
  EXPECT_EQ(engine.markerColor.red, 0xa0a0);
  EXPECT_EQ(engine.markerColor.green, 0x2020);
  EXPECT_EQ(engine.markerColor.blue, 0xf0f0);
}
