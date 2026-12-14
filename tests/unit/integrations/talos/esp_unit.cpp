#include <gtest/gtest.h>
#include <imgui.h>

#include <memory>
#include <rgf/integrations/talos/esp.hpp>
#include <rgf/integrations/talos/projection.hpp>

namespace {

constexpr float kFrameSeconds{1.0F / 60.0F};

struct GuiDeleter {
  void operator()(ImGuiContext* context) const {
    ImGui::DestroyContext(context);
  }
};

TEST(TalosEsp, DrawsVisibleBoundsWhenTheObjectOriginIsBelowTheScreen) {
  const std::unique_ptr<ImGuiContext, GuiDeleter> kGui{ImGui::CreateContext()};
  ImGuiIO& inputOutput{ImGui::GetIO()};
  constexpr ImVec2 kSize{800.0F, 600.0F};
  inputOutput.DisplaySize = kSize;
  inputOutput.DeltaTime = kFrameSeconds;
  inputOutput.IniFilename = nullptr;
  unsigned char* pixels{};
  int width{};
  int height{};
  inputOutput.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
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
