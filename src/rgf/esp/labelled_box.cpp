#include <imgui.h>

#include <algorithm>
#include <rgf/esp/labelled_box.hpp>

namespace rgf::esp {

void DrawLabelledBox(const math::ScreenRect& rect, std::string_view label,
                     std::uint32_t color) noexcept {
  constexpr ImU32 kOutline{0xe0000000};
  constexpr float kOutlineThickness{3.0F};
  constexpr float kLabelGap{3.0F};
  ImDrawList& draw{*ImGui::GetBackgroundDrawList()};
  const ImVec2 kMin{rect.left, rect.top};
  const ImVec2 kMax{rect.right, rect.bottom};
  draw.AddRect(kMin, kMax, kOutline, 0.0F, ImDrawFlags_None, kOutlineThickness);
  draw.AddRect(kMin, kMax, color);
  if (!label.empty()) {
    const ImVec2 kText{
        rect.left, std::max(0.0F, rect.top - ImGui::GetFontSize() - kLabelGap)};
    const char* const kBegin{label.data()};
    const char* const kEnd{kBegin + label.size()};
    draw.AddText(ImVec2{kText.x + 1.0F, kText.y + 1.0F}, kOutline, kBegin,
                 kEnd);
    draw.AddText(kText, color, kBegin, kEnd);
  }
}

}  // namespace rgf::esp
