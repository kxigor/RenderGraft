#include <imgui.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <integrations/talos/view.hpp>
#include <rgf/ui/menu.hpp>

namespace integrations::talos {

void DrawStatus() noexcept {
  constexpr std::size_t kLabelChars{80};
  constexpr float kMargin{12.0F};
  constexpr float kPaddingX{10.0F};
  constexpr float kPaddingY{6.0F};
  constexpr float kRadius{5.0F};
  constexpr ImU32 kBackground{IM_COL32(13, 23, 31, 220)};
  constexpr ImU32 kText{IM_COL32(176, 239, 248, 255)};
  std::array<char, kLabelChars> text{};
  std::snprintf(text.data(), text.size(), "RenderGraft  |  Talos  |  %.0f FPS",
                static_cast<double>(ImGui::GetIO().Framerate));
  const ImVec2 kSize{ImGui::CalcTextSize(text.data())};
  const ImVec2 kStart{kMargin, kMargin};
  const ImVec2 kEnd{kStart.x + kSize.x + (2.0F * kPaddingX),
                    kStart.y + kSize.y + (2.0F * kPaddingY)};
  ImDrawList& draw{*ImGui::GetForegroundDrawList()};
  draw.AddRectFilled(kStart, kEnd, kBackground, kRadius);
  draw.AddText(ImVec2{kStart.x + kPaddingX, kStart.y + kPaddingY}, kText,
               text.data());
}

void DrawMenu(Settings& settings, rgf::ui::MenuFooter footer) noexcept {
  bool open{settings.menu.load()};
  if (!open) {
    return;
  }
  rgf::ui::SetNextMenuLayout();
  if (ImGui::Begin("RenderGraft | The Talos Principle", &open,
                   ImGuiWindowFlags_AlwaysAutoResize)) {
    bool esp{settings.esp.load()};
    if (ImGui::Checkbox("Object ESP", &esp)) {
      settings.esp.store(esp);
    }
    if (rgf::ui::DrawMenuFooter(footer)) {
      settings.unload.store(true);
    }
  }
  ImGui::End();
  settings.menu.store(open);
}

}  // namespace integrations::talos
