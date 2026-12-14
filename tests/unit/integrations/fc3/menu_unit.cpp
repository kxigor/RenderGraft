#include <gtest/gtest.h>
#include <imgui.h>
#include <windows.h>

#include <integrations/fc3/menu.hpp>
#include <integrations/fc3/settings.hpp>
#include <support/imgui_context.hpp>

namespace {

TEST(Fc3Menu, TogglesInputCaptureAndHidesTheImGuiCursor) {
  const auto kContext{rgf::test::CreateGuiContext()};
  const integrations::fc3::settings::Settings& settings{
      integrations::fc3::settings::Current()};
  ASSERT_TRUE(settings.menuVisible);
  EXPECT_TRUE(
      integrations::fc3::menu::HandleMessage(nullptr, WM_MOUSEMOVE, 0, 0));
  EXPECT_FALSE(integrations::fc3::menu::HandleMessage(nullptr, WM_PAINT, 0, 0));

  EXPECT_TRUE(integrations::fc3::menu::HandleMessage(nullptr, WM_KEYDOWN,
                                                     VK_INSERT, 0));
  ASSERT_FALSE(settings.menuVisible);
  EXPECT_FALSE(
      integrations::fc3::menu::HandleMessage(nullptr, WM_MOUSEMOVE, 0, 0));
  ImGui::GetIO().MouseDrawCursor = true;
  integrations::fc3::menu::Draw();
  EXPECT_FALSE(ImGui::GetIO().MouseDrawCursor);

  EXPECT_TRUE(integrations::fc3::menu::HandleMessage(nullptr, WM_KEYDOWN,
                                                     VK_INSERT, 0));
  EXPECT_TRUE(settings.menuVisible);
  EXPECT_FALSE(settings.unloadRequested);
}

}  // namespace
