#include <gtest/gtest.h>
#include <imgui.h>

#include <memory>
#include <rgf/integrations/doom3/menu.hpp>

namespace {

using rgf::integrations::doom3::Menu;
using rgf::integrations::doom3::Settings;
using rgf::integrations::doom3::internal::InputState;
using rgf::integrations::doom3::internal::kInsertKey;

struct GuiDeleter {
  void operator()(ImGuiContext* context) const {
    ImGui::DestroyContext(context);
  }
};

TEST(Doom3Menu, TogglesOnPressAndClosesOnFocusLoss) {
  const std::unique_ptr<ImGuiContext, GuiDeleter> kGui{ImGui::CreateContext()};
  constexpr ImVec2 kDisplay{640.0F, 480.0F};
  ImGui::GetIO().DisplaySize = kDisplay;
  Settings settings;
  Menu menu{settings};
  InputState input{.focused = true};
  input.keys.at(kInsertKey) = 1;
  menu.Input(input);
  ASSERT_TRUE(settings.menu.load());
  EXPECT_TRUE(ImGui::GetIO().MouseDrawCursor);
  menu.Input(input);
  EXPECT_TRUE(settings.menu.load());
  input.keys.at(kInsertKey) = 0;
  menu.Input(input);
  input.keys.at(kInsertKey) = 1;
  menu.Input(input);
  EXPECT_FALSE(settings.menu.load());
  input.keys.at(kInsertKey) = 0;
  menu.Input(input);
  input.keys.at(kInsertKey) = 1;
  menu.Input(input);
  ASSERT_TRUE(settings.menu.load());
  input.focused = false;
  menu.Input(input);
  EXPECT_FALSE(settings.menu.load());
  EXPECT_FALSE(ImGui::GetIO().MouseDrawCursor);
}

}  // namespace
