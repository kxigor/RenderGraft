#pragma once

#include <imgui.h>

#include <memory>

namespace rgf::test {

using GuiContext =
    std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)>;

[[nodiscard]] inline GuiContext CreateGuiContext() {
  return GuiContext{ImGui::CreateContext(), &ImGui::DestroyContext};
}

inline void ConfigureGuiDisplay(ImVec2 size) {
  constexpr float kFrameSeconds{1.0F / 60.0F};
  ImGuiIO& inputOutput{ImGui::GetIO()};
  inputOutput.DisplaySize = size;
  inputOutput.DeltaTime = kFrameSeconds;
  inputOutput.IniFilename = nullptr;
  unsigned char* pixels{};
  int width{};
  int height{};
  inputOutput.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
}

}  // namespace rgf::test
