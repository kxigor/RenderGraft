#include <GL/gl.h>
#include <imgui.h>
#include <imgui_impl_opengl2.h>
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <expected>
#include <memory>
#include <rgf/render/opengl/context.hpp>
#include <rgf/render/opengl/overlay.hpp>
#include <rgf/win/error.hpp>
#include <string>
#include <system_error>
#include <utility>

namespace rgf::render::opengl {
namespace {

class GlErrorCategory final : public std::error_category {
 public:
  [[nodiscard]] const char* name() const noexcept override { return "OpenGL"; }
  [[nodiscard]] std::string message(int condition) const override {
    switch (condition) {
      case GL_INVALID_ENUM:
        return "invalid enum";
      case GL_INVALID_VALUE:
        return "invalid value";
      case GL_INVALID_OPERATION:
        return "invalid operation";
      case GL_STACK_OVERFLOW:
        return "stack overflow";
      case GL_STACK_UNDERFLOW:
        return "stack underflow";
      case GL_OUT_OF_MEMORY:
        return "out of memory";
      default:
        return "unknown OpenGL error";
    }
  }
};

[[nodiscard]] std::expected<void, std::error_code> CheckGl() noexcept {
  const GLenum kError{glGetError()};
  if (kError != GL_NO_ERROR) {
    static const GlErrorCategory kCategory{};
    return std::unexpected{
        std::error_code{static_cast<int>(kError), kCategory}};
  }
  return {};
}

class CurrentContext {
 public:
  CurrentContext() noexcept
      : kDevice_{wglGetCurrentDC()}, kContext_{wglGetCurrentContext()} {}
  CurrentContext(const CurrentContext&) = delete;
  CurrentContext& operator=(const CurrentContext&) = delete;
  CurrentContext(CurrentContext&&) = delete;
  CurrentContext& operator=(CurrentContext&&) = delete;
  ~CurrentContext() {
    if (!Restore()) {
      std::terminate();
    }
  }

  [[nodiscard]] std::expected<void, std::error_code> Bind(
      HDC device, HGLRC context) noexcept {
    changed_ = true;
    if (wglMakeCurrent(device, context) == FALSE) {
      return std::unexpected{win::LastError()};
    }
    return {};
  }

  [[nodiscard]] std::expected<void, std::error_code> Restore() noexcept {
    if (changed_) {
      if (wglMakeCurrent(kDevice_, kContext_) == FALSE) {
        return std::unexpected{win::LastError()};
      }
      changed_ = false;
    }
    return {};
  }

 private:
  HDC__* const kDevice_;
  HGLRC__* const kContext_;
  bool changed_{};
};

class GuiBinding {
 public:
  GuiBinding() noexcept : kPrevious_{ImGui::GetCurrentContext()} {}
  GuiBinding(const GuiBinding&) = delete;
  GuiBinding& operator=(const GuiBinding&) = delete;
  GuiBinding(GuiBinding&&) = delete;
  GuiBinding& operator=(GuiBinding&&) = delete;
  ~GuiBinding() { ImGui::SetCurrentContext(kPrevious_); }

 private:
  ImGuiContext* const kPrevious_;
};

struct GuiDeleter {
  void operator()(ImGuiContext* context) const noexcept {
    ImGui::DestroyContext(context);
  }
};

}  // namespace

class Overlay::Binding {
 public:
  Binding(HDC device, Context context) noexcept
      : kDevice_{device}, context_{std::move(context)} {}
  Binding(const Binding&) = delete;
  Binding& operator=(const Binding&) = delete;
  Binding(Binding&&) = delete;
  Binding& operator=(Binding&&) = delete;
  ~Binding() {
    if (!Reset()) {
      std::terminate();
    }
  }

  [[nodiscard]] std::expected<void, std::error_code> Initialize() {
    CurrentContext current;
    const auto kBound{current.Bind(kDevice_, context_.Get())};
    if (!kBound) {
      return kBound;
    }
    const GuiBinding kGui{};
    IMGUI_CHECKVERSION();
    gui_.reset(ImGui::CreateContext());
    if (!gui_) {
      return std::unexpected{
          std::make_error_code(std::errc::not_enough_memory)};
    }
    ImGui::SetCurrentContext(gui_.get());
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().LogFilename = nullptr;
    ImGui::StyleColorsDark();
    if (!ImGui_ImplOpenGL2_Init()) {
      return std::unexpected{std::make_error_code(std::errc::not_supported)};
    }
    ready_ = true;
    const auto kGl{CheckGl()};
    const auto kRestored{current.Restore()};
    return kRestored ? kGl : kRestored;
  }

  [[nodiscard]] std::expected<void, std::error_code> Draw(
      HWND window, FrameCallback onInput, FrameCallback onFrame) {
    RECT client{};
    if (GetClientRect(window, &client) == FALSE) {
      return std::unexpected{win::LastError()};
    }
    if (client.right <= 0 || client.bottom <= 0) {
      return {};
    }
    CurrentContext current;
    const auto kBound{current.Bind(kDevice_, context_.Get())};
    if (!kBound) {
      return kBound;
    }
    const GuiBinding kGui{};
    ImGui::SetCurrentContext(gui_.get());
    Prepare(client);
    ImGui_ImplOpenGL2_NewFrame();
    onInput();
    ImGui::NewFrame();
    onFrame();
    ImGui::Render();
    glDrawBuffer(GL_BACK);
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
    glFlush();
    const auto kGl{CheckGl()};
    const auto kRestored{current.Restore()};
    return kRestored ? kGl : kRestored;
  }

  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept {
    if (gui_) {
      CurrentContext current;
      const auto kBound{current.Bind(kDevice_, context_.Get())};
      if (!kBound) {
        return kBound;
      }
      const GuiBinding kGui{};
      ImGui::SetCurrentContext(gui_.get());
      if (ready_) {
        ImGui_ImplOpenGL2_Shutdown();
        ready_ = false;
      }
      gui_.reset();
      const auto kGl{CheckGl()};
      const auto kRestored{current.Restore()};
      if (!kGl || !kRestored) {
        return kRestored ? kGl : kRestored;
      }
    }
    return context_.Reset();
  }

 private:
  void Prepare(const RECT& client) noexcept {
    constexpr float kMinimumDelta{0.001F};
    constexpr float kMaximumDelta{0.25F};
    const auto kNow{std::chrono::steady_clock::now()};
    const float kElapsed{
        std::chrono::duration<float>{kNow - previous_}.count()};
    previous_ = kNow;
    ImGuiIO& inputOutput{ImGui::GetIO()};
    inputOutput.DisplaySize = ImVec2{static_cast<float>(client.right),
                                     static_cast<float>(client.bottom)};
    inputOutput.DeltaTime = std::clamp(kElapsed, kMinimumDelta, kMaximumDelta);
  }

  HDC__* const kDevice_;
  Context context_;
  std::unique_ptr<ImGuiContext, GuiDeleter> gui_;
  std::chrono::steady_clock::time_point previous_{
      std::chrono::steady_clock::now()};
  bool ready_{};
};

Overlay::Overlay(HWND window) noexcept : kWindow_{window} {}
Overlay::Overlay(Overlay&&) noexcept = default;
Overlay::~Overlay() = default;

std::expected<void, std::error_code> Overlay::Draw(HDC device,
                                                   FrameCallback onInput,
                                                   FrameCallback onFrame) {
  if (device == nullptr || kWindow_ == nullptr || onInput == nullptr ||
      onFrame == nullptr) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  const HWND__* const kWindow{WindowFromDC(device)};
  if (kWindow != kWindow_) {
    return {};
  }
  if (!binding_) {
    auto context{Context::Create(device)};
    if (!context) {
      return std::unexpected{context.error()};
    }
    binding_ = std::make_unique<Binding>(device, std::move(*context));
    const auto kInitialized{binding_->Initialize()};
    if (!kInitialized) {
      return kInitialized;
    }
  }
  return binding_->Draw(kWindow_, onInput, onFrame);
}

std::expected<void, std::error_code> Overlay::Reset() noexcept {
  if (binding_) {
    const auto kReset{binding_->Reset()};
    if (!kReset) {
      return kReset;
    }
    binding_.reset();
  }
  return {};
}

}  // namespace rgf::render::opengl
