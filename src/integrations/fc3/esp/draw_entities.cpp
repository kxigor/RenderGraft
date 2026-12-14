#include <imgui.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <integrations/fc3/reach.hpp>
#include <integrations/fc3/settings.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/math/projection.hpp>
#include <rgf/math/screen.hpp>

#include "draw.hpp"
#include "internal/kind.hpp"
#include "palette.hpp"
#include "visibility.hpp"

namespace integrations::fc3::esp {

namespace {

constexpr float kPropRadius{2.0F};
constexpr float kBoxThickness{1.5F};
constexpr float kVehicleThickness{2.5F};
constexpr float kLabelLift{14.0F};
constexpr std::size_t kLabelChars{64};
constexpr int kTriangleSides{3};
constexpr std::uint32_t kBlockedColour{0xFF3030C0};
constexpr float kHeadHalf{0.13F};
constexpr float kHeadThickness{1.0F};

[[nodiscard]] std::optional<rgf::math::ScreenRect> ProjectBox(
    const EntityInfo& entity, const rgf::math::Matrix4& projection, float width,
    float height) noexcept {
  return rgf::math::ProjectCorners(entity.box, entity.transform, projection,
                                   width, height);
}

void DrawLabel(const EntityInfo& entity, const rgf::math::ScreenRect& rect,
               ImU32 colour) {
  std::array<char, kLabelChars> label{};
  std::snprintf(label.data(), label.size(), "h%.1f",
                static_cast<double>(entity.box.Extent().z));
  ImGui::GetBackgroundDrawList()->AddText(
      ImVec2{rect.left, rect.top - kLabelLift}, colour, label.data());
}

void DrawAimBox(const EntityInfo& entity, const rgf::math::Matrix4& projection,
                const ImVec2& display, ImU32 colour) {
  if (!rgf::config::Current().espAimBoxes.load()) {
    return;
  }

  const std::optional<rgf::math::Vec3> kBone{entity.head ? entity.head
                                                         : entity.body};
  if (!kBone) {
    return;
  }

  const ImU32 kInk{(rgf::config::Current().aimWeightReach.load() > 0.0F &&
                    ReachOf(entity.address) <= 0.0F)
                       ? kBlockedColour
                       : colour};

  const std::optional<rgf::math::ScreenRect> kRect{
      rgf::math::ProjectCube(rgf::math::FrameAt(entity.transform, *kBone),
                             kHeadHalf, projection, display.x, display.y)};
  if (!kRect) {
    return;
  }

  ImGui::GetBackgroundDrawList()->AddRect(ImVec2{kRect->left, kRect->top},
                                          ImVec2{kRect->right, kRect->bottom},
                                          kInk, 0.0F, 0, kHeadThickness);
}

void DrawBox(const EntityInfo& entity, const rgf::math::Matrix4& projection,
             const ImVec2& display, ImU32 colour, float thickness) {
  const std::optional<rgf::math::ScreenRect> kRect{
      ProjectBox(entity, projection, display.x, display.y)};
  if (!kRect) {
    return;
  }

  ImGui::GetBackgroundDrawList()->AddRect(ImVec2{kRect->left, kRect->top},
                                          ImVec2{kRect->right, kRect->bottom},
                                          colour, 0.0F, 0, thickness);
  DrawLabel(entity, *kRect, colour);
}

enum class MarkerShape : std::uint8_t { Ring, Triangle };

void DrawMarker(const EntityInfo& entity, const rgf::math::Matrix4& projection,
                const ImVec2& display, ImU32 colour, MarkerShape shape) {
  const std::optional<rgf::math::ScreenRect> kRect{
      ProjectBox(entity, projection, display.x, display.y)};
  if (!kRect) {
    return;
  }

  const ImVec2 kCentre{(kRect->left + kRect->right) * rgf::math::kHalf,
                       (kRect->top + kRect->bottom) * rgf::math::kHalf};
  const float kRadius{(kRect->bottom - kRect->top) * rgf::math::kHalf};
  if (shape == MarkerShape::Triangle) {
    ImGui::GetBackgroundDrawList()->AddNgon(kCentre, kRadius, colour,
                                            kTriangleSides, kBoxThickness);
    return;
  }

  ImGui::GetBackgroundDrawList()->AddCircle(kCentre, kRadius, colour, 0,
                                            kBoxThickness);
  DrawLabel(entity, *kRect, colour);
}

void DrawDot(const EntityInfo& entity, const rgf::math::Matrix4& projection,
             const ImVec2& display, ImU32 colour) {
  const std::optional<rgf::math::ScreenPoint> kPoint{rgf::math::WorldToScreen(
      projection, entity.transform.Translation(), display.x, display.y)};
  if (kPoint) {
    ImGui::GetBackgroundDrawList()->AddCircleFilled(
        ImVec2{kPoint->x, kPoint->y}, kPropRadius, colour);
  }
}

}  // namespace

void DrawEntities(const rgf::math::Vec3& eye,
                  const rgf::math::Matrix4& projection, const ImVec2& display) {
  const EntitySnapshot& kSnapshot{LastSnapshot()};
  const PawnInfo* const kSelf{FindSelf(kSnapshot)};

  for (const EntityInfo& kEntity : Entities(kSnapshot)) {
    if ((kEntity.transform.Translation() - eye).Length() > kDrawDistance) {
      continue;
    }

    const Kind kKind{KindOf(kEntity, kSelf)};
    if (!Shown(kKind)) {
      continue;
    }

    const ImU32 kColour{ColourOf(kEntity, kKind)};
    if (kKind == Kind::Prop) {
      DrawDot(kEntity, projection, display, kColour);
      continue;
    }

    if (kKind == Kind::Bird) {
      DrawMarker(kEntity, projection, display, kColour, MarkerShape::Triangle);
    } else if (kKind == Kind::Animal || kKind == Kind::Predator) {
      DrawMarker(kEntity, projection, display, kColour, MarkerShape::Ring);
    } else {
      DrawBox(kEntity, projection, display, kColour,
              kKind == Kind::Vehicle ? kVehicleThickness : kBoxThickness);
    }

    DrawAimBox(kEntity, projection, display, kColour);
  }
}

}  // namespace integrations::fc3::esp
