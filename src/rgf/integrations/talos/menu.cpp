#include <imgui.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <limits>
#include <rgf/integrations/talos/menu.hpp>
#include <rgf/math/scale.hpp>
#include <rgf/win/error.hpp>

namespace rgf::integrations::talos {

Menu::Menu(Settings& settings, HWND window) noexcept
    : kSettings_{settings}, kWindow_{window} {}

void Menu::Key(USHORT key, bool down) noexcept {
  if (key == VK_INSERT) {
    if (down && !insertHeld_) {
      const bool kOpen{!kSettings_.menu.load()};
      kSettings_.menu.store(kOpen);
      centerCursor_ = kOpen;
    }
    insertHeld_ = down;
  }
  if (key == VK_END && down) {
    kSettings_.unload.store(true);
  }
}

void Menu::Mouse(const internal::MouseInput& mouse) noexcept {
  if ((mouse.flags & MOUSE_MOVE_ABSOLUTE) == 0) {
    delta_.x += static_cast<float>(mouse.x);
    delta_.y += static_cast<float>(mouse.y);
  }
  constexpr std::array<USHORT, internal::kMouseButtons> kPress{
      RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_DOWN,
      RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_BUTTON_4_DOWN,
      RI_MOUSE_BUTTON_5_DOWN};
  constexpr std::array<USHORT, internal::kMouseButtons> kRelease{
      RI_MOUSE_LEFT_BUTTON_UP, RI_MOUSE_RIGHT_BUTTON_UP,
      RI_MOUSE_MIDDLE_BUTTON_UP, RI_MOUSE_BUTTON_4_UP, RI_MOUSE_BUTTON_5_UP};
  for (std::size_t index{}; index < buttons_.size(); ++index) {
    if ((mouse.buttonFlags & kPress.at(index)) != 0) {
      buttons_.at(index) = true;
    }
    if ((mouse.buttonFlags & kRelease.at(index)) != 0) {
      buttons_.at(index) = false;
    }
  }
  if ((mouse.buttonFlags & RI_MOUSE_WHEEL) != 0) {
    wheel_ +=
        static_cast<float>(mouse.buttonData) / static_cast<float>(WHEEL_DELTA);
  }
}

std::expected<void, std::error_code> Menu::Message(const MSG& message) {
  if (GetForegroundWindow() != kWindow_) {
    return {};
  }
  const std::scoped_lock kLock{mutex_};
  if (message.message == WM_INPUT) {
    internal::RawInput input{};
    UINT size{sizeof(input)};
    const UINT kRead{GetRawInputData(
        /*hRawInput = */ std::bit_cast<HRAWINPUT>(message.lParam),
        /*uiCommand = */ RID_INPUT, /*pData = */ &input,
        /*pcbSize = */ &size, /*cbSizeHeader = */ sizeof(RAWINPUTHEADER))};
    if (kRead == std::numeric_limits<UINT>::max()) {
      return std::unexpected{win::LastError()};
    }
    if (input.header.dwType == RIM_TYPEMOUSE) {
      internal::MouseInput mouse{};
      std::memcpy(&mouse, input.payload.data(), sizeof(mouse));
      Mouse(mouse);
    } else if (input.header.dwType == RIM_TYPEKEYBOARD) {
      RAWKEYBOARD keyboard{};
      std::memcpy(&keyboard, input.payload.data(), sizeof(keyboard));
      Key(keyboard.VKey, (keyboard.Flags & RI_KEY_BREAK) == 0);
    }
  } else if (message.message == WM_KEYDOWN ||
             message.message == WM_SYSKEYDOWN) {
    Key(static_cast<USHORT>(message.wParam), true);
  } else if (message.message == WM_KEYUP || message.message == WM_SYSKEYUP) {
    Key(static_cast<USHORT>(message.wParam), false);
  }
  return {};
}

void Menu::Input() noexcept {
  const std::scoped_lock kLock{mutex_};
  const bool kFocused{GetForegroundWindow() == kWindow_};
  if (!kFocused) {
    kSettings_.menu.store(false);
    insertHeld_ = false;
    buttons_.fill(false);
  }
  ImGuiIO& inputOutput{ImGui::GetIO()};
  if (centerCursor_) {
    cursor_ = math::ScreenPoint{.x = inputOutput.DisplaySize.x * math::kHalf,
                                .y = inputOutput.DisplaySize.y * math::kHalf};
    delta_ = {};
    centerCursor_ = false;
  }
  cursor_.x = std::clamp(cursor_.x + delta_.x, 0.0F, inputOutput.DisplaySize.x);
  cursor_.y = std::clamp(cursor_.y + delta_.y, 0.0F, inputOutput.DisplaySize.y);
  delta_ = {};
  const bool kVisible{kSettings_.menu.load()};
  inputOutput.AddFocusEvent(kFocused);
  inputOutput.MouseDrawCursor = kVisible;
  constexpr float kNoPosition{-std::numeric_limits<float>::max()};
  inputOutput.AddMousePosEvent(kVisible ? cursor_.x : kNoPosition,
                               kVisible ? cursor_.y : kNoPosition);
  for (std::size_t index{}; index < buttons_.size(); ++index) {
    inputOutput.AddMouseButtonEvent(static_cast<int>(index),
                                    kVisible && buttons_.at(index));
  }
  inputOutput.AddMouseWheelEvent(0.0F, kVisible ? wheel_ : 0.0F);
  wheel_ = 0.0F;
}

void Menu::Draw() noexcept {
  bool open{kSettings_.menu.load()};
  if (!open) {
    return;
  }
  constexpr float kMenuWidth{360.0F};
  constexpr float kMenuOffset{48.0F};
  ImGui::SetNextWindowPos(ImVec2{kMenuOffset, kMenuOffset},
                          ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2{kMenuWidth, 0.0F}, ImGuiCond_Always);
  if (ImGui::Begin("RenderGraft | The Talos Principle", &open,
                   ImGuiWindowFlags_AlwaysAutoResize)) {
    bool esp{kSettings_.esp.load()};
    if (ImGui::Checkbox("Object ESP", &esp)) {
      kSettings_.esp.store(esp);
    }
    ImGui::Separator();
    ImGui::TextDisabled("Insert: menu   End: unload");
    if (ImGui::Button("Unload DLL")) {
      kSettings_.unload.store(true);
    }
  }
  ImGui::End();
  kSettings_.menu.store(open);
}

}  // namespace rgf::integrations::talos
