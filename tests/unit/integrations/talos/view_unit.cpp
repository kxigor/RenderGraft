#include <gtest/gtest.h>
#include <imgui.h>

#include <integrations/talos/view.hpp>
#include <support/imgui_context.hpp>

namespace {

constexpr ImVec2 kDisplay{800.0F, 600.0F};

TEST(TalosView, StatusIsVisibleImmediatelyAndDoesNotCaptureInputOnHover) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);

  ImGui::NewFrame();
  integrations::talos::DrawStatus();
  ImGui::Render();

  ASSERT_NE(ImGui::GetDrawData(), nullptr);
  EXPECT_GT(ImGui::GetDrawData()->TotalVtxCount, 0);

  constexpr ImVec2 kInsideStatus{20.0F, 20.0F};
  ImGui::GetIO().AddMousePosEvent(kInsideStatus.x, kInsideStatus.y);
  ImGui::NewFrame();
  integrations::talos::DrawStatus();
  ImGui::Render();

  EXPECT_FALSE(ImGui::GetIO().WantCaptureKeyboard);
  EXPECT_FALSE(ImGui::GetIO().WantCaptureMouse);
}

TEST(TalosView, HiddenMenuLeavesTheFrameEmpty) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);
  integrations::talos::Settings settings;

  ImGui::NewFrame();
  integrations::talos::DrawMenu(settings);
  ImGui::Render();

  ASSERT_NE(ImGui::GetDrawData(), nullptr);
  EXPECT_EQ(ImGui::GetDrawData()->TotalVtxCount, 0);
}

TEST(TalosView, VisibleMenuPreservesSettingsWithoutInput) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);
  integrations::talos::Settings settings;
  settings.menu.store(true);
  settings.esp.store(false);

  for (int frame{0}; frame < 2; ++frame) {
    ImGui::NewFrame();
    integrations::talos::DrawMenu(settings);
    ImGui::Render();
  }

  ASSERT_NE(ImGui::GetDrawData(), nullptr);
  EXPECT_GT(ImGui::GetDrawData()->TotalVtxCount, 0);
  EXPECT_TRUE(settings.menu.load());
  EXPECT_FALSE(settings.esp.load());
  EXPECT_FALSE(settings.unload.load());
}

}  // namespace
