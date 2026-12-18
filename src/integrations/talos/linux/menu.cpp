#include "menu.hpp"

#include <X11/keysym.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <integrations/talos/view.hpp>
#include <limits>
#include <rgf/math/scale.hpp>

namespace integrations::talos {
namespace {

constexpr unsigned int kWheelLeft{6};
constexpr unsigned int kWheelRight{7};
constexpr unsigned int kButtonBack{8};
constexpr unsigned int kButtonForward{9};

}  // namespace

LinuxMenu::LinuxMenu(Settings& settings) noexcept : kSettings_{settings} {}

void LinuxMenu::Key(KeySym symbol, bool down, bool repeat) noexcept {
  if (symbol == XK_Insert) {
    if (down && !insertHeld_) {
      const bool kOpen{!kSettings_.menu.load()};
      kSettings_.menu.store(kOpen);
      centerCursor_ = kOpen;
      delta_ = {};
      wheel_ = {};
      buttons_.fill(false);
      pressed_.fill(false);
    }
    if (!repeat) {
      insertHeld_ = down;
    }
  } else if (symbol == XK_End && down) {
    kSettings_.unload.store(true);
  }
}

void LinuxMenu::Button(unsigned int button, bool down) noexcept {
  constexpr std::array<unsigned int, kMouseButtons> kButtons{
      Button1, Button3, Button2, kButtonBack, kButtonForward};
  for (std::size_t index{}; index < kButtons.size(); ++index) {
    if (button == kButtons.at(index)) {
      buttons_.at(index) = down;
      pressed_.at(index) |= down;
      return;
    }
  }
  if (!down) {
    return;
  }
  switch (button) {
    case Button4:
      wheel_.y += 1.0F;
      break;
    case Button5:
      wheel_.y -= 1.0F;
      break;
    case kWheelLeft:
      wheel_.x += 1.0F;
      break;
    case kWheelRight:
      wheel_.x -= 1.0F;
      break;
    default:
      break;
  }
}

void LinuxMenu::LoseFocus() noexcept {
  focused_ = false;
  insertHeld_ = false;
  centerCursor_ = false;
  buttons_.fill(false);
  pressed_.fill(false);
  delta_ = {};
  wheel_ = {};
  kSettings_.menu.store(false);
}

bool LinuxMenu::Event(const XEvent& event, KeySym symbol,
                      bool repeat) noexcept {
  const std::scoped_lock kLock{mutex_};
  if (event.type == FocusOut || event.type == UnmapNotify) {
    LoseFocus();
  } else if (event.type == FocusIn) {
    focused_ = true;
  }
  if (!focused_) {
    return false;
  }
  const bool kVisible{kSettings_.menu.load()};
  if (event.type == KeyPress || event.type == KeyRelease) {
    Key(symbol, event.type == KeyPress, repeat);
    return symbol == XK_Insert || symbol == XK_End ||
           (kVisible && event.type == KeyPress);
  }
  if (event.type == ButtonPress || event.type == ButtonRelease) {
    if (kVisible) {
      Button(event.xbutton.button, event.type == ButtonPress);
    }
    // Releases still reach the game so a button held before opening can clear.
    return kVisible && event.type == ButtonPress;
  }
  return kVisible && event.type == MotionNotify;
}

void LinuxMenu::RawMotion(XIRawEvent& event) noexcept {
  const std::scoped_lock kLock{mutex_};
  // Talos ignores core-device copies of physical mouse motion.
  constexpr int kCorePointer{2};
  constexpr int kCoreKeyboard{3};
  if (!focused_ || !kSettings_.menu.load() || event.valuators.mask_len <= 0 ||
      event.valuators.mask == nullptr || event.raw_values == nullptr ||
      event.deviceid == kCorePointer || event.deviceid == kCoreKeyboard) {
    return;
  }
  std::size_t value{};
  for (std::size_t axis{}; axis < 2; ++axis) {
    if ((event.valuators.mask[0] & (1U << axis)) == 0) {
      continue;
    }
    const double kMotion{event.raw_values[value]};
    if (std::isfinite(kMotion)) {
      (axis == 0 ? delta_.x : delta_.y) += static_cast<float>(kMotion);
    }
    event.raw_values[value] = 0.0;
    if (event.valuators.values != nullptr) {
      event.valuators.values[value] = 0.0;
    }
    ++value;
  }
}

void LinuxMenu::Input() noexcept {
  const std::scoped_lock kLock{mutex_};
  ImGuiIO& inputOutput{ImGui::GetIO()};
  if (centerCursor_) {
    cursor_ = {.x = inputOutput.DisplaySize.x * rgf::math::kHalf,
               .y = inputOutput.DisplaySize.y * rgf::math::kHalf};
    centerCursor_ = false;
  }
  cursor_.x = std::clamp(cursor_.x + delta_.x, 0.0F, inputOutput.DisplaySize.x);
  cursor_.y = std::clamp(cursor_.y + delta_.y, 0.0F, inputOutput.DisplaySize.y);
  delta_ = {};
  const bool kVisible{focused_ && kSettings_.menu.load()};
  inputOutput.AddFocusEvent(focused_);
  inputOutput.MouseDrawCursor = kVisible;
  constexpr float kNoPosition{-std::numeric_limits<float>::max()};
  inputOutput.AddMousePosEvent(kVisible ? cursor_.x : kNoPosition,
                               kVisible ? cursor_.y : kNoPosition);
  for (std::size_t index{}; index < buttons_.size(); ++index) {
    // A press and release can both arrive between two presentation callbacks.
    inputOutput.AddMouseButtonEvent(
        static_cast<int>(index),
        kVisible && (buttons_.at(index) || pressed_.at(index)));
  }
  pressed_.fill(false);
  inputOutput.AddMouseWheelEvent(kVisible ? wheel_.x : 0.0F,
                                 kVisible ? wheel_.y : 0.0F);
  wheel_ = {};
}

void LinuxMenu::Draw() noexcept {
  constexpr rgf::ui::MenuFooter kFooter{.button = "Stop overlay",
                                        .hint = "Insert: menu   End: stop"};
  DrawMenu(kSettings_, kFooter);
}

}  // namespace integrations::talos
