#include <imgui.h>

#include <chrono>
#include <cstddef>
#include <rgf/esp/labelled_box.hpp>
#include <rgf/integrations/doom3/esp.hpp>
#include <rgf/integrations/doom3/projection.hpp>
#include <string>

namespace rgf::integrations::doom3 {
namespace {

void DrawEntity(const EspEntity& entity, const math::ScreenRect& rect) {
  constexpr ImU32 kVisible{0xff7fef70};
  constexpr ImU32 kOccluded{0xff40baff};
  const ImU32 kColor{entity.visible ? kVisible : kOccluded};
  const std::string kLabel{entity.name + "  " + std::to_string(entity.health) +
                           " HP"};
  esp::DrawLabelledBox(rect, kLabel, kColor);
}

}  // namespace

std::size_t DrawEsp(const SceneFrame& scene) {
  constexpr std::chrono::milliseconds kMaximumAge{250};
  if (std::chrono::steady_clock::now() - scene.captured > kMaximumAge) {
    return 0;
  }
  const ImVec2 kSize{ImGui::GetIO().DisplaySize};
  std::size_t drawn{};
  for (const auto& entity : scene.entities) {
    const auto kRect{ProjectEntity(entity, scene.view, kSize.x, kSize.y)};
    if (kRect) {
      DrawEntity(entity, *kRect);
      ++drawn;
    }
  }
  return drawn;
}

}  // namespace rgf::integrations::doom3
