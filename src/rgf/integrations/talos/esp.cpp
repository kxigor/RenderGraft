#include <imgui.h>

#include <cstdint>
#include <rgf/esp/labelled_box.hpp>
#include <rgf/integrations/talos/esp.hpp>
#include <rgf/math/projection.hpp>
#include <rgf/math/screen.hpp>
#include <string_view>

namespace rgf::integrations::talos {
namespace {

struct ObjectStyle {
  std::string_view label;
  std::uint32_t color{};
};

[[nodiscard]] ObjectStyle Style(ObjectKind kind) noexcept {
  constexpr std::uint32_t kThreat{IM_COL32(255, 90, 90, 255)};
  constexpr std::uint32_t kJammer{IM_COL32(80, 230, 255, 255)};
  constexpr std::uint32_t kConnector{IM_COL32(200, 150, 255, 255)};
  constexpr std::uint32_t kCarriable{IM_COL32(255, 175, 90, 255)};
  constexpr std::uint32_t kFan{IM_COL32(100, 170, 255, 255)};
  constexpr std::uint32_t kSigil{IM_COL32(255, 220, 80, 255)};
  constexpr std::uint32_t kControl{IM_COL32(110, 235, 140, 255)};
  constexpr std::uint32_t kArranger{IM_COL32(235, 235, 235, 255)};
  switch (kind) {
    case ObjectKind::Mine:
      return {.label = "Mine", .color = kThreat};
    case ObjectKind::Turret:
      return {.label = "Turret", .color = kThreat};
    case ObjectKind::Jammer:
      return {.label = "Jammer", .color = kJammer};
    case ObjectKind::Connector:
      return {.label = "Connector", .color = kConnector};
    case ObjectKind::CarriableItem:
      return {.label = "Carriable item", .color = kCarriable};
    case ObjectKind::Fan:
      return {.label = "Fan", .color = kFan};
    case ObjectKind::Sigil:
      return {.label = "Sigil", .color = kSigil};
    case ObjectKind::Switch:
      return {.label = "Switch", .color = kControl};
    case ObjectKind::PressurePlate:
      return {.label = "Pressure plate", .color = kControl};
    case ObjectKind::PuzzleArranger:
      return {.label = "Puzzle arranger", .color = kArranger};
    case ObjectKind::Unknown:
    default:
      return {};
  }
}

}  // namespace

std::size_t DrawEsp(const SceneFrame& scene) noexcept {
  const ImVec2 kSize{ImGui::GetIO().DisplaySize};
  constexpr math::Matrix4 kIdentity{
      .cells = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F,
                1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}};
  std::size_t drawn{};
  for (const auto& object : scene.objects) {
    const auto kStyle{Style(object.kind)};
    if (kStyle.label.empty()) {
      continue;
    }
    const auto kRect{math::ProjectCorners(object.bounds, kIdentity,
                                          scene.projection, kSize.x, kSize.y)};
    if (!kRect || kRect->right < 0.0F || kRect->left > kSize.x ||
        kRect->bottom < 0.0F || kRect->top > kSize.y) {
      continue;
    }
    esp::DrawLabelledBox(*kRect, kStyle.label, kStyle.color);
    ++drawn;
  }
  return drawn;
}

}  // namespace rgf::integrations::talos
