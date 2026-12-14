#include <imgui.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>
#include <rgf/integrations/doom3/menu.hpp>
#include <rgf/math/scale.hpp>

namespace rgf::integrations::doom3 {
namespace {

[[nodiscard]] float MouseDelta(std::int32_t current,
                               std::int32_t previous) noexcept {
  return static_cast<float>(
      std::bit_cast<std::int32_t>(std::bit_cast<std::uint32_t>(current) -
                                  std::bit_cast<std::uint32_t>(previous)));
}

void AimControls(Settings& settings) noexcept {
  bool aim{settings.aim.load()};
  if (ImGui::Checkbox("Aim assist (hold Mouse4)", &aim)) {
    settings.aim.store(aim);
  }
  float cone{settings.aimCone.load()};
  if (ImGui::SliderFloat("Capture FOV", &cone, kMinimumAimCone, kMaximumAimCone,
                         "%.0f deg")) {
    settings.aimCone.store(cone);
  }
}

}  // namespace

Menu::Menu(Settings& settings) noexcept : kSettings_{settings} {}

void Menu::Input(const internal::InputState& input) noexcept {
  ImGuiIO& inputOutput{ImGui::GetIO()};
  const bool kInsert{input.focused && input.keys.at(internal::kInsertKey) != 0};
  if (kInsert && !insertHeld_) {
    const bool kOpen{!kSettings_.menu.load()};
    kSettings_.menu.store(kOpen);
    if (kOpen) {
      cursor_ = math::ScreenPoint{.x = inputOutput.DisplaySize.x * math::kHalf,
                                  .y = inputOutput.DisplaySize.y * math::kHalf};
      previousMouse_ = input.mouse;
    }
  }
  insertHeld_ = kInsert;
  if (!input.focused) {
    kSettings_.menu.store(false);
  }
  const bool kVisible{kSettings_.menu.load()};
  cursor_.x =
      std::clamp(cursor_.x + MouseDelta(input.mouse.x, previousMouse_.x), 0.0F,
                 inputOutput.DisplaySize.x);
  cursor_.y =
      std::clamp(cursor_.y + MouseDelta(input.mouse.y, previousMouse_.y), 0.0F,
                 inputOutput.DisplaySize.y);
  previousMouse_ = input.mouse;
  inputOutput.AddFocusEvent(input.focused);
  inputOutput.MouseDrawCursor = kVisible;
  constexpr float kNoPosition{-std::numeric_limits<float>::max()};
  inputOutput.AddMousePosEvent(kVisible ? cursor_.x : kNoPosition,
                               kVisible ? cursor_.y : kNoPosition);
  inputOutput.AddMouseButtonEvent(
      0, kVisible && input.keys.at(internal::kMouse1Key) != 0);
  inputOutput.AddMouseButtonEvent(
      1, kVisible && input.keys.at(internal::kMouse2Key) != 0);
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
  if (ImGui::Begin("RenderGraft | Doom 3", &open,
                   ImGuiWindowFlags_AlwaysAutoResize)) {
    bool esp{kSettings_.esp.load()};
    if (ImGui::Checkbox("Enemy ESP", &esp)) {
      kSettings_.esp.store(esp);
    }
    ImGui::TextDisabled("Green: visible   Orange: occluded");
    ImGui::Separator();
    AimControls(kSettings_);
    ImGui::Separator();
    ImGui::TextDisabled("Insert: menu   End: unload");
    if (ImGui::Button("Unload DLL")) {
      kSettings_.unload.store(true);
    }
  }
  ImGui::End();
  kSettings_.menu.store(open);
}

}  // namespace rgf::integrations::doom3
