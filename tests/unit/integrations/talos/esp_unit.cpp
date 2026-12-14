#include <gtest/gtest.h>
#include <imgui.h>

#include <rgf/integrations/talos/esp.hpp>
#include <rgf/integrations/talos/projection.hpp>
#include <support/imgui_context.hpp>

namespace {

TEST(TalosEsp, DrawsVisibleBoundsWhenTheObjectOriginIsBelowTheScreen) {
  const auto kGui{rgf::test::CreateGuiContext()};
  constexpr ImVec2 kSize{800.0F, 600.0F};
  rgf::test::ConfigureGuiDisplay(kSize);
  const rgf::integrations::talos::internal::Camera kCamera{
      .projection = {.cells = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F,
                               0.0F, 0.0F, -1.0F, -0.1F, 0.0F, 0.0F, -1.0F,
                               0.0F}},
      .view = {1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, -1.7, 0.0, 0.0, 1.0, 0.0}};
  const auto kProjection{rgf::integrations::talos::ViewProjection(kCamera)};
  ASSERT_TRUE(kProjection.has_value());
  const rgf::integrations::talos::SceneFrame kFrame{
      .projection = *kProjection,
      .objects = {{.bounds = {.min = {.x = -0.5F, .y = 0.0F, .z = -2.5F},
                              .max = {.x = 0.5F, .y = 1.3F, .z = -1.5F}},
                   .kind = rgf::integrations::talos::ObjectKind::Jammer}}};
  ImGui::NewFrame();
  EXPECT_EQ(rgf::integrations::talos::DrawEsp(kFrame), 1U);
  ImGui::Render();
  ASSERT_NE(ImGui::GetDrawData(), nullptr);
  EXPECT_GT(ImGui::GetDrawData()->TotalVtxCount, 0);
}

}  // namespace
