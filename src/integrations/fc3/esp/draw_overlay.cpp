#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <integrations/fc3/settings.hpp>
#include <optional>
#include <rgf/math/angle.hpp>

#include "draw.hpp"

namespace integrations::fc3::esp {

namespace {

constexpr float kConeThickness{1.0F};
constexpr ImU32 kConeColour{0x50FFFFFF};
constexpr float kCrosshairArm{11.0F};
constexpr float kCrosshairThickness{1.5F};

}  // namespace

void DrawAimCone(const ImVec2& display, float verticalFov) {
  const rgf::config::Settings& kSettings{rgf::config::Current()};
  if (!kSettings.aimEnabled.load()) {
    return;
  }

  const float kEdge{std::tan(verticalFov * rgf::math::kHalf)};
  if (kEdge <= 0.0F) {
    return;
  }

  const float kCone{rgf::math::HalfAngle(kSettings.aimConeDegrees.load())};
  if (kCone >= rgf::math::kQuarterTurn) {
    return;
  }

  const float kRadius{display.y * rgf::math::kHalf * std::tan(kCone) / kEdge};
  if (!std::isfinite(kRadius) || kRadius <= 0.0F) {
    return;
  }

  ImGui::GetBackgroundDrawList()->AddCircle(
      ImVec2{display.x * rgf::math::kHalf, display.y * rgf::math::kHalf},
      std::min(kRadius, display.y), kConeColour, 0, kConeThickness);
}

void DrawCrosshair(const std::optional<rgf::math::ScreenPoint>& point,
                   ImU32 colour) {
  if (!point) {
    return;
  }

  ImDrawList* list{ImGui::GetBackgroundDrawList()};
  list->AddLine(ImVec2{point->x - kCrosshairArm, point->y},
                ImVec2{point->x + kCrosshairArm, point->y}, colour,
                kCrosshairThickness);
  list->AddLine(ImVec2{point->x, point->y - kCrosshairArm},
                ImVec2{point->x, point->y + kCrosshairArm}, colour,
                kCrosshairThickness);
}

}  // namespace integrations::fc3::esp
