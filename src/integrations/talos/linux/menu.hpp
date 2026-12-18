#pragma once

#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <X11/keysym.h>

#include <array>
#include <cstddef>
#include <integrations/talos/settings.hpp>
#include <mutex>
#include <rgf/math/screen_types.hpp>

namespace integrations::talos {

class LinuxMenu {
 public:
  explicit LinuxMenu(Settings& settings) noexcept;

  [[nodiscard]] bool Event(const XEvent& event, KeySym symbol,
                           bool repeat) noexcept;
  void RawMotion(XIRawEvent& event) noexcept;
  void Input() noexcept;
  void Draw() noexcept;

 private:
  void Key(KeySym symbol, bool down, bool repeat) noexcept;
  void Button(unsigned int button, bool down) noexcept;
  void LoseFocus() noexcept;

  static constexpr std::size_t kMouseButtons{5};

  Settings& kSettings_;
  std::mutex mutex_;
  std::array<bool, kMouseButtons> buttons_{};
  std::array<bool, kMouseButtons> pressed_{};
  rgf::math::ScreenPoint delta_{};
  rgf::math::ScreenPoint cursor_{};
  rgf::math::ScreenPoint wheel_{};
  bool focused_{true};
  bool insertHeld_{};
  bool centerCursor_{};
};

}  // namespace integrations::talos
