#include <gtest/gtest.h>
#include <imgui.h>

#include <chrono>
#include <support/imgui_context.hpp>

#include "internal/gui_context.hpp"

namespace {

namespace gui = rgf::render::internal;

TEST(RenderGui, CreatesAnIsolatedContextAndRestoresAnEmptyBinding) {
  ASSERT_EQ(ImGui::GetCurrentContext(), nullptr);
  gui::GuiContext overlay{};
  {
    const gui::GuiBinding kBinding{};
    ASSERT_TRUE(gui::InitializeGui(overlay));
    ASSERT_EQ(ImGui::GetCurrentContext(), overlay.get());
    EXPECT_EQ(ImGui::GetIO().IniFilename, nullptr);
    EXPECT_EQ(ImGui::GetIO().LogFilename, nullptr);
  }
  EXPECT_EQ(ImGui::GetCurrentContext(), nullptr);
}

TEST(RenderGui, RestoresTheHostAfterInitializationBindingAndShutdown) {
  const auto kHost{rgf::test::CreateGuiContext()};
  gui::GuiContext overlay{};
  {
    const gui::GuiBinding kBinding{};
    ASSERT_TRUE(gui::InitializeGui(overlay));
    ASSERT_NE(overlay.get(), kHost.get());
    EXPECT_EQ(ImGui::GetCurrentContext(), overlay.get());
  }
  ASSERT_EQ(ImGui::GetCurrentContext(), kHost.get());
  {
    const gui::GuiBinding kBinding{overlay};
    EXPECT_EQ(ImGui::GetCurrentContext(), overlay.get());
  }
  ASSERT_EQ(ImGui::GetCurrentContext(), kHost.get());
  {
    const gui::GuiBinding kBinding{overlay};
    overlay.reset();
  }
  EXPECT_EQ(ImGui::GetCurrentContext(), kHost.get());
}

TEST(RenderGui, UpdatesTheDisplayAndClampsEachFrameInterval) {
  using Clock = std::chrono::steady_clock;
  constexpr ImVec2 kDisplay{640.0F, 480.0F};
  constexpr float kMinimumDelta{0.001F};
  constexpr float kMaximumDelta{0.25F};
  const auto kContext{rgf::test::CreateGuiContext()};
  const auto kStart{Clock::now()};
  auto previous{kStart - std::chrono::seconds{1}};
  gui::PrepareGuiFrame(kDisplay, previous);
  EXPECT_GE(previous, kStart);
  EXPECT_LE(previous, Clock::now());
  EXPECT_FLOAT_EQ(ImGui::GetIO().DisplaySize.x, kDisplay.x);
  EXPECT_FLOAT_EQ(ImGui::GetIO().DisplaySize.y, kDisplay.y);
  EXPECT_FLOAT_EQ(ImGui::GetIO().DeltaTime, kMaximumDelta);

  previous = Clock::now() + std::chrono::hours{1};
  gui::PrepareGuiFrame(kDisplay, previous);
  EXPECT_FLOAT_EQ(ImGui::GetIO().DeltaTime, kMinimumDelta);
  EXPECT_LE(previous, Clock::now());
}

void QueueInput() noexcept {
  EXPECT_EQ(ImGui::GetFrameCount(), 0);
  ImGui::GetIO().AddKeyEvent(ImGuiKey_A, true);
}

void DrawFrame() noexcept {
  EXPECT_EQ(ImGui::GetFrameCount(), 1);
  EXPECT_TRUE(ImGui::IsKeyDown(ImGuiKey_A));
  ImGui::GetBackgroundDrawList()->AddRectFilled(
      ImVec2{}, ImGui::GetIO().DisplaySize, IM_COL32_WHITE);
}

TEST(RenderGui, ProcessesInputBeforeDrawingTheFrame) {
  constexpr ImVec2 kDisplay{640.0F, 480.0F};
  const auto kContext{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);
  gui::RenderGuiFrame(&QueueInput, &DrawFrame);
  ASSERT_NE(ImGui::GetDrawData(), nullptr);
  EXPECT_GT(ImGui::GetDrawData()->TotalVtxCount, 0);
}

}  // namespace
