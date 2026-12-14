#pragma once

#include <imgui.h>

#include <chrono>
#include <expected>
#include <memory>
#include <rgf/render/frame.hpp>
#include <system_error>

namespace rgf::render::internal {

struct GuiDeleter {
  void operator()(ImGuiContext* context) const noexcept;
};

using GuiContext = std::unique_ptr<ImGuiContext, GuiDeleter>;

class GuiBinding {
 public:
  GuiBinding() noexcept;
  explicit GuiBinding(const GuiContext& context) noexcept;
  GuiBinding(const GuiBinding&) = delete;
  GuiBinding& operator=(const GuiBinding&) = delete;
  GuiBinding(GuiBinding&&) = delete;
  GuiBinding& operator=(GuiBinding&&) = delete;
  ~GuiBinding();

 private:
  ImGuiContext* const kPrevious_;
};

[[nodiscard]] std::expected<void, std::error_code> InitializeGui(
    GuiContext& context);

void PrepareGuiFrame(ImVec2 size,
                     std::chrono::steady_clock::time_point& previous) noexcept;

void RenderGuiFrame(FrameCallback onInput, FrameCallback onFrame);

}  // namespace rgf::render::internal
