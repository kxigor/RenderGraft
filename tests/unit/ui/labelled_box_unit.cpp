#include <gtest/gtest.h>
#include <imgui.h>

#include <rgf/ui/labelled_box.hpp>
#include <string_view>
#include <support/imgui_context.hpp>

namespace {

[[nodiscard]] int VertexCount(std::string_view label) {
  constexpr rgf::math::ScreenRect kRect{
      .left = 32.0F, .top = 40.0F, .right = 100.0F, .bottom = 120.0F};
  constexpr ImU32 kWhite{0xffffffff};
  ImGui::NewFrame();
  rgf::ui::DrawLabelledBox(kRect, label, kWhite);
  ImGui::Render();
  return ImGui::GetDrawData()->TotalVtxCount;
}

TEST(LabelledBox, DrawsEmptyBoxesAndRespectsTheLabelLength) {
  constexpr ImVec2 kDisplay{640.0F, 480.0F};
  const auto kGui{rgf::test::CreateGuiContext()};
  rgf::test::ConfigureGuiDisplay(kDisplay);

  const int kBox{VertexCount({})};
  const int kLabelled{VertexCount("A")};
  EXPECT_GT(kBox, 0);
  EXPECT_GT(kLabelled, kBox);
  EXPECT_EQ(VertexCount(std::string_view{"AB", 1}), kLabelled);
}

}  // namespace
