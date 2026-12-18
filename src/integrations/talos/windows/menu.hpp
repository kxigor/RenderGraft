#pragma once

#include <windows.h>

#include <array>
#include <expected>
#include <integrations/talos/settings.hpp>
#include <integrations/talos/windows/input.hpp>
#include <mutex>
#include <rgf/math/screen_types.hpp>
#include <system_error>

namespace integrations::talos {

class WindowsMenu {
 public:
  WindowsMenu(Settings& settings, HWND window) noexcept;

  [[nodiscard]] std::expected<void, std::error_code> Message(
      const MSG& message);
  void Input() noexcept;
  void Draw() noexcept;

 private:
  void Key(USHORT key, bool down) noexcept;
  void Mouse(const windows_profile::MouseInput& mouse) noexcept;

  Settings& kSettings_;
  HWND__* const kWindow_;
  std::mutex mutex_;
  std::array<bool, windows_profile::kMouseButtons> buttons_{};
  rgf::math::ScreenPoint delta_{};
  rgf::math::ScreenPoint cursor_{};
  float wheel_{};
  bool insertHeld_{};
  bool centerCursor_{};
};

}  // namespace integrations::talos
