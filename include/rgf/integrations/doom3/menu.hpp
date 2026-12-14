#pragma once

#include <rgf/integrations/doom3/internal/layout.hpp>
#include <rgf/integrations/doom3/settings.hpp>
#include <rgf/math/screen_types.hpp>

namespace rgf::integrations::doom3 {

class Menu {
 public:
  explicit Menu(Settings& settings) noexcept;

  void Input(const internal::InputState& input) noexcept;
  void Draw() noexcept;

 private:
  Settings& kSettings_;
  internal::MousePosition previousMouse_{};
  math::ScreenPoint cursor_{};
  bool insertHeld_{};
};

}  // namespace rgf::integrations::doom3
