#include <gtest/gtest.h>
#include <imgui.h>
#include <windows.h>

#include <array>
#include <expected>
#include <memory>
#include <optional>
#include <rgf/render/opengl/context.hpp>
#include <rgf/render/opengl/overlay.hpp>
#include <rgf/render/opengl/swap_hook.hpp>
#include <rgf/win/error.hpp>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>

#include "GL/gl.h"

namespace {

constexpr std::size_t kViewportCells{4};
constexpr std::size_t kHeightCell{3};
constexpr std::array<GLint, kViewportCells> kViewport{1, 2, 31, 41};

struct WindowDeleter {
  void operator()(HWND window) const {
    EXPECT_NE(DestroyWindow(window), FALSE) << rgf::win::LastError().message();
  }
};

struct DcDeleter {
  HWND window{};

  void operator()(HDC device) const {
    EXPECT_NE(ReleaseDC(window, device), 0) << rgf::win::LastError().message();
  }
};

struct GuiDeleter {
  void operator()(ImGuiContext* context) const {
    ImGui::DestroyContext(context);
  }
};

void NoInput() noexcept {}

void DrawFrame() noexcept {
  constexpr ImU32 kWhite{0xffffffff};
  constexpr float kTextPosition{20.0F};
  ImGui::GetBackgroundDrawList()->AddText(ImVec2{kTextPosition, kTextPosition},
                                          kWhite, "OpenGL overlay test");
}

[[nodiscard]] rgf::render::opengl::SwapBuffersFn& SwapOriginal() {
  static rgf::render::opengl::SwapBuffersFn original{};
  return original;
}

[[nodiscard]] unsigned& SwapCalls() {
  static unsigned calls{};
  return calls;
}

BOOL WINAPI SwapDetour(HDC device) {
  ++SwapCalls();
  return SwapOriginal()(device);
}

class OpenGlOverlayUnit : public testing::Test {
 protected:
  void SetUp() override {
    constexpr int kWindowExtent{128};
    window_.reset(CreateWindowExW(
        0, L"STATIC", L"RenderGraft OpenGL test", WS_POPUP, 0, 0, kWindowExtent,
        kWindowExtent, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr));
    ASSERT_NE(window_.get(), nullptr) << rgf::win::LastError().message();
    device_ = std::unique_ptr<HDC__, DcDeleter>{
        GetDC(window_.get()), DcDeleter{.window = window_.get()}};
    ASSERT_NE(device_.get(), nullptr) << rgf::win::LastError().message();
    constexpr BYTE kColorBits{24};
    const PIXELFORMATDESCRIPTOR kFormat{
        .nSize = sizeof(PIXELFORMATDESCRIPTOR),
        .nVersion = 1,
        .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        .iPixelType = PFD_TYPE_RGBA,
        .cColorBits = kColorBits};
    const int kPixelFormat{ChoosePixelFormat(device_.get(), &kFormat)};
    ASSERT_NE(kPixelFormat, 0) << rgf::win::LastError().message();
    ASSERT_NE(SetPixelFormat(device_.get(), kPixelFormat, &kFormat), FALSE)
        << rgf::win::LastError().message();
    auto context{rgf::render::opengl::Context::Create(device_.get())};
    ASSERT_TRUE(context.has_value()) << context.error().message();
    context_.emplace(std::move(*context));
    ASSERT_NE(wglMakeCurrent(device_.get(), context_->Get()), FALSE)
        << rgf::win::LastError().message();
  }

  void TearDown() override {
    EXPECT_NE(wglMakeCurrent(nullptr, nullptr), FALSE)
        << rgf::win::LastError().message();
  }

  [[nodiscard]] HWND Window() const noexcept { return window_.get(); }
  [[nodiscard]] HDC Device() const noexcept { return device_.get(); }
  [[nodiscard]] HGLRC GraphicsContext() const {
    if (!context_.has_value()) {
      throw std::logic_error{"OpenGL fixture setup did not create a context"};
    }
    return context_->Get();
  }

 private:
  std::unique_ptr<HWND__, WindowDeleter> window_;
  std::unique_ptr<HDC__, DcDeleter> device_;
  std::optional<rgf::render::opengl::Context> context_;
};

TEST_F(OpenGlOverlayUnit, PreservesTheApplicationsContexts) {
  const std::unique_ptr<ImGuiContext, GuiDeleter> kGui{ImGui::CreateContext()};
  rgf::render::opengl::Overlay overlay{Window()};
  const auto kFirst{overlay.Draw(Device(), &NoInput, &DrawFrame)};
  ASSERT_TRUE(kFirst.has_value()) << kFirst.error().message();
  const auto kSecond{overlay.Draw(Device(), &NoInput, &DrawFrame)};
  ASSERT_TRUE(kSecond.has_value()) << kSecond.error().message();
  EXPECT_EQ(wglGetCurrentContext(), GraphicsContext());
  EXPECT_EQ(ImGui::GetCurrentContext(), kGui.get());
}

TEST_F(OpenGlOverlayUnit, PreservesGraphicsState) {
  glMatrixMode(GL_PROJECTION);
  glViewport(kViewport.at(0), kViewport.at(1), kViewport.at(2),
             kViewport.at(kHeightCell));
  rgf::render::opengl::Overlay overlay{Window()};
  const auto kFrame{overlay.Draw(Device(), &NoInput, &DrawFrame)};
  ASSERT_TRUE(kFrame.has_value()) << kFrame.error().message();
  GLint mode{};
  glGetIntegerv(GL_MATRIX_MODE, &mode);
  EXPECT_EQ(mode, GL_PROJECTION);
  std::array<GLint, kViewportCells> viewport{};
  glGetIntegerv(GL_VIEWPORT, viewport.data());
  EXPECT_EQ(viewport, kViewport);
}

TEST_F(OpenGlOverlayUnit, ReleasesGraphicsResourcesOnAWorkerThread) {
  const std::unique_ptr<ImGuiContext, GuiDeleter> kGui{ImGui::CreateContext()};
  rgf::render::opengl::Overlay overlay{Window()};
  const auto kFrame{overlay.Draw(Device(), &NoInput, &DrawFrame)};
  ASSERT_TRUE(kFrame.has_value()) << kFrame.error().message();
  std::expected<void, std::error_code> reset;
  std::jthread worker{[&overlay, &reset] { reset = overlay.Reset(); }};
  worker.join();
  EXPECT_TRUE(reset.has_value()) << reset.error().message();
  EXPECT_EQ(wglGetCurrentContext(), GraphicsContext());
  EXPECT_EQ(ImGui::GetCurrentContext(), kGui.get());
}

TEST_F(OpenGlOverlayUnit, SwapHookReachesTheOriginalAndRestoresIt) {
  auto hook{rgf::render::opengl::CreateSwapHook(&SwapDetour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  SwapOriginal() = hook->Original<rgf::render::opengl::SwapBuffersFn>();
  SwapCalls() = 0;
  const auto kEnabled{hook->Enable()};
  ASSERT_TRUE(kEnabled.has_value()) << kEnabled.error().message();
  EXPECT_NE(SwapBuffers(Device()), FALSE);
  EXPECT_EQ(SwapCalls(), 1U);
  const auto kDisabled{hook->Disable()};
  ASSERT_TRUE(kDisabled.has_value()) << kDisabled.error().message();
  EXPECT_NE(SwapBuffers(Device()), FALSE);
  EXPECT_EQ(SwapCalls(), 1U);
  SwapOriginal() = nullptr;
}

}  // namespace
