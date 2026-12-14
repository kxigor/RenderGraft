#include "gui_context.hpp"

#include <algorithm>

namespace rgf::render::internal {

void GuiDeleter::operator()(ImGuiContext* context) const noexcept {
  ImGui::DestroyContext(context);
}

GuiBinding::GuiBinding() noexcept : kPrevious_{ImGui::GetCurrentContext()} {}

GuiBinding::GuiBinding(const GuiContext& context) noexcept : GuiBinding{} {
  ImGui::SetCurrentContext(context.get());
}

GuiBinding::~GuiBinding() { ImGui::SetCurrentContext(kPrevious_); }

std::expected<void, std::error_code> InitializeGui(GuiContext& context) {
  IMGUI_CHECKVERSION();
  context.reset(ImGui::CreateContext());
  if (!context) {
    return std::unexpected{std::make_error_code(std::errc::not_enough_memory)};
  }
  ImGui::SetCurrentContext(context.get());
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::GetIO().LogFilename = nullptr;
  ImGui::StyleColorsDark();
  return {};
}

void PrepareGuiFrame(ImVec2 size,
                     std::chrono::steady_clock::time_point& previous) noexcept {
  constexpr float kMinimumDelta{0.001F};
  constexpr float kMaximumDelta{0.25F};
  const auto kNow{std::chrono::steady_clock::now()};
  const float kElapsed{std::chrono::duration<float>{kNow - previous}.count()};
  previous = kNow;
  ImGuiIO& inputOutput{ImGui::GetIO()};
  inputOutput.DisplaySize = size;
  inputOutput.DeltaTime = std::clamp(kElapsed, kMinimumDelta, kMaximumDelta);
}

void RenderGuiFrame(FrameCallback onInput, FrameCallback onFrame) {
  onInput();
  ImGui::NewFrame();
  onFrame();
  ImGui::Render();
}

}  // namespace rgf::render::internal
