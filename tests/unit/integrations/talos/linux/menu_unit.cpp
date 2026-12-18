#include <gtest/gtest.h>

#include <array>
#include <integrations/talos/settings.hpp>
#include <rgf/math/scale.hpp>
#include <support/imgui_context.hpp>

#include "linux/menu.hpp"

namespace {

using integrations::talos::LinuxMenu;
using integrations::talos::Settings;

constexpr ImVec2 kDisplay{800.0F, 600.0F};
constexpr int kMouseDevice{10};

[[nodiscard]] XEvent Event(int type, unsigned int button = 0) {
  XEvent event{};
  event.type = type;
  if (type == ButtonPress || type == ButtonRelease) {
    event.xbutton.button = button;
  }
  return event;
}

void Frame(LinuxMenu& menu) {
  menu.Input();
  ImGui::NewFrame();
  menu.Draw();
  ImGui::Render();
}

void QueueClick(LinuxMenu& menu) {
  EXPECT_TRUE(menu.Event(Event(ButtonPress, Button1), NoSymbol, false));
  EXPECT_FALSE(menu.Event(Event(ButtonRelease, Button1), NoSymbol, false));
}

TEST(TalosLinuxMenu, InsertTogglesOncePerPhysicalPressIncludingX11RepeatPairs) {
  Settings settings;
  LinuxMenu menu{settings};
  EXPECT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  ASSERT_TRUE(settings.menu.load());
  EXPECT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  EXPECT_TRUE(menu.Event(Event(KeyRelease), XK_Insert, true));
  EXPECT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  EXPECT_TRUE(settings.menu.load());
  EXPECT_TRUE(menu.Event(Event(KeyRelease), XK_Insert, false));
  EXPECT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  EXPECT_FALSE(settings.menu.load());
}

TEST(TalosLinuxMenu, CapturesNewInputAndPreservesReleasesAndWindowEvents) {
  Settings settings;
  LinuxMenu menu{settings};
  EXPECT_FALSE(menu.Event(Event(KeyPress), XK_w, false));
  EXPECT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  EXPECT_TRUE(menu.Event(Event(KeyPress), XK_w, false));
  EXPECT_FALSE(menu.Event(Event(KeyRelease), XK_w, false));
  EXPECT_TRUE(menu.Event(Event(ButtonPress, Button1), NoSymbol, false));
  EXPECT_FALSE(menu.Event(Event(ButtonRelease, Button1), NoSymbol, false));
  EXPECT_TRUE(menu.Event(Event(MotionNotify), NoSymbol, false));
  EXPECT_FALSE(menu.Event(Event(ConfigureNotify), NoSymbol, false));
  EXPECT_FALSE(menu.Event(Event(ClientMessage), NoSymbol, false));
}

TEST(TalosLinuxMenu, FocusLossClosesMenuAndIgnoresHotkeysUntilFocusReturns) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);
  Settings settings;
  LinuxMenu menu{settings};
  ASSERT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  Frame(menu);
  EXPECT_TRUE(ImGui::GetIO().MouseDrawCursor);
  EXPECT_FALSE(menu.Event(Event(FocusOut), NoSymbol, false));
  EXPECT_FALSE(menu.Event(Event(KeyPress), XK_End, false));
  Frame(menu);
  EXPECT_FALSE(settings.menu.load());
  EXPECT_FALSE(settings.unload.load());
  EXPECT_FALSE(ImGui::GetIO().MouseDrawCursor);
  EXPECT_FALSE(menu.Event(Event(FocusIn), NoSymbol, false));
  EXPECT_TRUE(menu.Event(Event(KeyPress), XK_End, false));
  EXPECT_TRUE(settings.unload.load());
}

TEST(TalosLinuxMenu,
     RawMotionMovesTheCursorAndStopsReachingTheGameOnlyWhileOpen) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);
  Settings settings;
  LinuxMenu menu{settings};
  constexpr ImVec2 kDelta{24.0F, -16.0F};
  unsigned char mask{1U | 2U};
  std::array<double, 2> raw{kDelta.x, kDelta.y};
  std::array<double, 2> values{raw};
  XIRawEvent motion{
      .deviceid = kMouseDevice,
      .valuators = {.mask_len = 1, .mask = &mask, .values = values.data()},
      .raw_values = raw.data()};
  menu.RawMotion(motion);
  EXPECT_EQ(raw, values);
  ASSERT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  Frame(menu);
  menu.RawMotion(motion);
  Frame(menu);
  EXPECT_DOUBLE_EQ(raw.at(0), 0.0);
  EXPECT_DOUBLE_EQ(values.at(1), 0.0);
  EXPECT_FLOAT_EQ(ImGui::GetIO().MousePos.x,
                  (kDisplay.x * rgf::math::kHalf) + kDelta.x);
  EXPECT_FLOAT_EQ(ImGui::GetIO().MousePos.y,
                  (kDisplay.y * rgf::math::kHalf) + kDelta.y);
  Frame(menu);
  EXPECT_FLOAT_EQ(ImGui::GetIO().MousePos.x,
                  (kDisplay.x * rgf::math::kHalf) + kDelta.x);
}

TEST(TalosLinuxMenu, PreservesShortClicksAndWheelDeltasUntilTheNextFrame) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);
  Settings settings;
  LinuxMenu menu{settings};
  ASSERT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  Frame(menu);
  QueueClick(menu);
  EXPECT_TRUE(menu.Event(Event(ButtonPress, Button4), NoSymbol, false));
  constexpr int kInputFrames{4};
  bool pressed{};
  bool released{};
  bool scrolled{};
  for (int frame{}; frame < kInputFrames; ++frame) {
    menu.Input();
    ImGui::NewFrame();
    const ImGuiIO& kInput{ImGui::GetIO()};
    released |= pressed && !kInput.MouseDown[ImGuiMouseButton_Left];
    pressed |= kInput.MouseDown[ImGuiMouseButton_Left];
    scrolled |= kInput.MouseWheel == 1.0F;
    menu.Draw();
    ImGui::Render();
  }
  EXPECT_TRUE(pressed);
  EXPECT_TRUE(released);
  EXPECT_TRUE(scrolled);
}

TEST(TalosLinuxMenu, MouseInputCanChangeSettingsAndRequestStop) {
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);
  Settings settings;
  LinuxMenu menu{settings};
  ASSERT_TRUE(menu.Event(Event(KeyPress), XK_Insert, false));
  Frame(menu);
  Frame(menu);

  constexpr ImVec2 kCheckbox{64.0F, 84.0F};
  const ImVec2 kStop{72.0F, 112.0F + ImGui::GetTextLineHeightWithSpacing()};
  unsigned char mask{1U | 2U};
  std::array<double, 2> raw{kCheckbox.x - (kDisplay.x * rgf::math::kHalf),
                            kCheckbox.y - (kDisplay.y * rgf::math::kHalf)};
  XIRawEvent motion{.deviceid = kMouseDevice,
                    .valuators = {.mask_len = 1, .mask = &mask},
                    .raw_values = raw.data()};
  const auto kClick = [&] {
    QueueClick(menu);
    Frame(menu);
    Frame(menu);
  };
  menu.RawMotion(motion);
  Frame(menu);
  kClick();
  EXPECT_FALSE(settings.esp.load());
  raw = {kStop.x - kCheckbox.x, kStop.y - kCheckbox.y};
  menu.RawMotion(motion);
  Frame(menu);
  kClick();
  EXPECT_TRUE(settings.unload.load());
}

}  // namespace
