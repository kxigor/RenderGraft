#include <gtest/gtest.h>
#include <imgui.h>
#include <windows.h>

#include <rgf/integrations/fc3/menu.hpp>
#include <rgf/integrations/fc3/settings.hpp>
#include <support/imgui_context.hpp>

namespace {

TEST(Fc3Menu, TogglesInputCaptureAndHidesTheImGuiCursor) {
  const auto kContext{rgf::test::CreateGuiContext()};
  const rgf::config::Settings& settings{rgf::config::Current()};
  ASSERT_TRUE(settings.menuVisible);
  EXPECT_TRUE(rgf::menu::HandleMessage(nullptr, WM_MOUSEMOVE, 0, 0));
  EXPECT_FALSE(rgf::menu::HandleMessage(nullptr, WM_PAINT, 0, 0));

  EXPECT_TRUE(rgf::menu::HandleMessage(nullptr, WM_KEYDOWN, VK_INSERT, 0));
  ASSERT_FALSE(settings.menuVisible);
  EXPECT_FALSE(rgf::menu::HandleMessage(nullptr, WM_MOUSEMOVE, 0, 0));
  ImGui::GetIO().MouseDrawCursor = true;
  rgf::menu::Draw();
  EXPECT_FALSE(ImGui::GetIO().MouseDrawCursor);

  EXPECT_TRUE(rgf::menu::HandleMessage(nullptr, WM_KEYDOWN, VK_INSERT, 0));
  EXPECT_TRUE(settings.menuVisible);
  EXPECT_FALSE(settings.unloadRequested);
}

}  // namespace
