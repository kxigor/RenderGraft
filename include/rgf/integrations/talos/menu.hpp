#pragma once

#include <windows.h>

#include <array>
#include <expected>
#include <mutex>
#include <rgf/integrations/talos/internal/layout.hpp>
#include <rgf/integrations/talos/settings.hpp>
#include <rgf/math/screen_types.hpp>
#include <system_error>

namespace rgf::integrations::talos {

class Menu {
 public:
  Menu(Settings& settings, HWND window) noexcept;

  [[nodiscard]] std::expected<void, std::error_code> Message(
      const MSG& message);
  void Input() noexcept;
  void Draw() noexcept;

 private:
  void Key(USHORT key, bool down) noexcept;
  void Mouse(const internal::MouseInput& mouse) noexcept;

  Settings& kSettings_;
  HWND__* const kWindow_;
  std::mutex mutex_;
  std::array<bool, internal::kMouseButtons> buttons_{};
  math::ScreenPoint delta_{};
  math::ScreenPoint cursor_{};
  float wheel_{};
  bool insertHeld_{};
  bool centerCursor_{};
};

}  // namespace rgf::integrations::talos
