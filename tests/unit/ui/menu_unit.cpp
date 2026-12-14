#include <gtest/gtest.h>
#include <imgui.h>

#include <rgf/ui/menu.hpp>
#include <support/imgui_context.hpp>

namespace {

void ExpectInitialLayout() {
  constexpr float kOffset{48.0F};
  constexpr float kWidth{360.0F};
  EXPECT_FLOAT_EQ(ImGui::GetWindowPos().x, kOffset);
  EXPECT_FLOAT_EQ(ImGui::GetWindowPos().y, kOffset);
  EXPECT_FLOAT_EQ(ImGui::GetWindowWidth(), kWidth);
}

TEST(MenuLayout, PositionsTheWindowAndWaitsForUserInput) {
  constexpr ImVec2 kDisplay{640.0F, 480.0F};
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);

  ImGui::NewFrame();
  rgf::ui::SetNextMenuLayout();
  bool open{true};
  const bool kVisible{
      ImGui::Begin("Menu", &open, ImGuiWindowFlags_AlwaysAutoResize)};
  EXPECT_TRUE(kVisible);
  if (kVisible) {
    ExpectInitialLayout();
    EXPECT_FALSE(rgf::ui::DrawUnloadButton());
  }
  ImGui::End();
  ImGui::Render();
  EXPECT_TRUE(open);
}

}  // namespace
