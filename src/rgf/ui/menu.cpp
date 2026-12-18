#include <imgui.h>

#include <rgf/ui/menu.hpp>

namespace rgf::ui {

void SetNextMenuLayout() noexcept {
  constexpr float kMenuWidth{360.0F};
  constexpr float kMenuOffset{48.0F};
  ImGui::SetNextWindowPos(ImVec2{kMenuOffset, kMenuOffset},
                          ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2{kMenuWidth, 0.0F}, ImGuiCond_Always);
}

bool DrawMenuFooter(const MenuFooter& footer) noexcept {
  if (footer.button == nullptr || *footer.button == '\0') {
    return false;
  }
  ImGui::Separator();
  if (footer.hint != nullptr && *footer.hint != '\0') {
    ImGui::TextDisabled("%s", footer.hint);
  }
  return ImGui::Button(footer.button);
}

}  // namespace rgf::ui
