#include <gtest/gtest.h>
#include <imgui.h>

#include <rgf/ui/menu.hpp>
#include <support/imgui_context.hpp>

namespace {

constexpr ImVec2 kDisplay{640.0F, 480.0F};

void ExpectInitialLayout() {
  constexpr float kOffset{48.0F};
  constexpr float kWidth{360.0F};
  EXPECT_FLOAT_EQ(ImGui::GetWindowPos().x, kOffset);
  EXPECT_FLOAT_EQ(ImGui::GetWindowPos().y, kOffset);
  EXPECT_FLOAT_EQ(ImGui::GetWindowWidth(), kWidth);
}

TEST(MenuLayout, PositionsTheWindowOnFirstUse) {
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
  }
  ImGui::End();
  ImGui::Render();
  EXPECT_TRUE(open);
}

float FooterHeight(const rgf::ui::MenuFooter& footer) {
  const float kStart{ImGui::GetCursorPosY()};
  EXPECT_FALSE(rgf::ui::DrawMenuFooter(footer));
  if (footer.button != nullptr) {
    EXPECT_EQ(ImGui::GetItemID(), ImGui::GetID(footer.button));
  }
  return ImGui::GetCursorPosY() - kStart;
}

TEST(MenuFooter, UsesTheButtonLabelAndReservesSpaceOnlyForVisibleHints) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);

  ImGui::NewFrame();
  const bool kVisible{ImGui::Begin("Menu")};
  EXPECT_TRUE(kVisible);
  if (kVisible) {
    EXPECT_FLOAT_EQ(FooterHeight({}), 0.0F);
    const float kPlain{FooterHeight({.button = "Stop"})};
    const float kEmpty{FooterHeight({.button = "Close", .hint = ""})};
    const float kWithHint{
        FooterHeight({.button = "Exit", .hint = "Press End"})};
    EXPECT_FLOAT_EQ(kPlain, kEmpty);
    EXPECT_GT(kWithHint, kPlain);
  }
  ImGui::End();
  ImGui::Render();
}

}  // namespace
