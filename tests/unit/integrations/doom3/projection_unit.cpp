#include <gtest/gtest.h>

#include <limits>
#include <rgf/integrations/doom3/projection.hpp>
#include <rgf/math/vec3.hpp>

namespace {

using rgf::integrations::doom3::EspEntity;
using rgf::integrations::doom3::ProjectEntity;
using rgf::integrations::doom3::internal::Basis;
using rgf::integrations::doom3::internal::RenderView;
using rgf::math::Vec3;

constexpr float kWidth{640.0F};
constexpr float kHeight{480.0F};
constexpr float kHalfWidth{kWidth * 0.5F};
constexpr float kHalfHeight{kHeight * 0.5F};
constexpr float kTolerance{0.01F};
constexpr float kDepth{10.0F};
constexpr float kOffset{3.0F};
constexpr Basis kIdentity{
    .axes = {Vec3{.x = 1.0F}, Vec3{.y = 1.0F}, Vec3{.z = 1.0F}}};
constexpr RenderView kView{.width = 640,
                           .height = 480,
                           .horizontalFov = 90.0F,
                           .verticalFov = 90.0F,
                           .axis = kIdentity};

[[nodiscard]] EspEntity BoxAt(const Vec3& origin) {
  return EspEntity{.bounds = {.min = {.x = -1.0F, .y = -1.0F, .z = -1.0F},
                              .max = {.x = 1.0F, .y = 1.0F, .z = 1.0F}},
                   .origin = origin,
                   .axis = kIdentity};
}

TEST(Doom3Projection, UsesPositiveXForwardAndPositiveYLeft) {
  const auto kCentre{
      ProjectEntity(BoxAt(Vec3{.x = kDepth}), kView, kWidth, kHeight)};
  ASSERT_TRUE(kCentre.has_value());
  EXPECT_NEAR(kCentre->left + kCentre->right, kWidth, kTolerance);
  EXPECT_NEAR(kCentre->top + kCentre->bottom, kHeight, kTolerance);
  const auto kLeft{ProjectEntity(BoxAt(Vec3{.x = kDepth, .y = kOffset}), kView,
                                 kWidth, kHeight)};
  const auto kUp{ProjectEntity(BoxAt(Vec3{.x = kDepth, .z = kOffset}), kView,
                               kWidth, kHeight)};
  ASSERT_TRUE(kLeft.has_value());
  ASSERT_TRUE(kUp.has_value());
  EXPECT_LT(kLeft->right, kHalfWidth);
  EXPECT_LT(kUp->bottom, kHalfHeight);
}

TEST(Doom3Projection, UsesBothNativeFovValuesWhenTheOutputIsStretched) {
  RenderView view{kView};
  constexpr float kNarrowFov{60.0F};
  view.verticalFov = kNarrowFov;
  const auto kSquare{
      ProjectEntity(BoxAt(Vec3{.x = kDepth}), kView, kWidth, kHeight)};
  const auto kNarrow{
      ProjectEntity(BoxAt(Vec3{.x = kDepth}), view, kWidth, kHeight)};
  ASSERT_TRUE(kSquare.has_value());
  ASSERT_TRUE(kNarrow.has_value());
  EXPECT_NEAR(kSquare->left, kNarrow->left, kTolerance);
  EXPECT_LT(kNarrow->top, kSquare->top);
}

TEST(Doom3Projection, FollowsTheNativeCameraOriginAndRotation) {
  RenderView view{kView};
  view.origin = Vec3{.x = kDepth, .y = -kDepth};
  view.axis =
      Basis{.axes = {Vec3{.y = 1.0F}, Vec3{.x = -1.0F}, Vec3{.z = 1.0F}}};
  const auto kRect{
      ProjectEntity(BoxAt(Vec3{.x = kDepth}), view, kWidth, kHeight)};
  ASSERT_TRUE(kRect.has_value());
  EXPECT_NEAR(kRect->left + kRect->right, kWidth, kTolerance);
  EXPECT_NEAR(kRect->top + kRect->bottom, kHeight, kTolerance);
}

TEST(Doom3Projection, ClipsBoxesWhichCrossTheNearPlane) {
  const auto kRect{
      ProjectEntity(BoxAt(Vec3{.x = 0.5F}), kView, kWidth, kHeight)};
  ASSERT_TRUE(kRect.has_value());
  EXPECT_FLOAT_EQ(kRect->left, 0.0F);
  EXPECT_FLOAT_EQ(kRect->top, 0.0F);
  EXPECT_FLOAT_EQ(kRect->right, kWidth);
  EXPECT_FLOAT_EQ(kRect->bottom, kHeight);
  EXPECT_FALSE(ProjectEntity(BoxAt(Vec3{.x = -kDepth}), kView, kWidth, kHeight)
                   .has_value());
}

TEST(Doom3Projection, ScalesTheNativeViewportIntoTheOutputSurface) {
  RenderView view{kView};
  constexpr int kOffsetX{160};
  constexpr int kOffsetY{120};
  view.x = kOffsetX;
  view.y = kOffsetY;
  view.width = kView.width / 2;
  view.height = kView.height / 2;
  const auto kRect{ProjectEntity(BoxAt(Vec3{.x = kDepth}), view, kWidth * 2.0F,
                                 kHeight * 2.0F)};
  ASSERT_TRUE(kRect.has_value());
  EXPECT_NEAR(kRect->left + kRect->right, kWidth * 2.0F, kTolerance);
  EXPECT_NEAR(kRect->top + kRect->bottom, kHeight * 2.0F, kTolerance);
}

TEST(Doom3Projection, RejectsInvalidCamerasBoundsAndOffscreenBoxes) {
  constexpr float kNaN{std::numeric_limits<float>::quiet_NaN()};
  RenderView view{kView};
  view.horizontalFov = kNaN;
  EXPECT_FALSE(ProjectEntity(BoxAt(Vec3{.x = kDepth}), view, kWidth, kHeight)
                   .has_value());
  EspEntity entity{BoxAt(Vec3{.x = kDepth})};
  entity.bounds.min.x = kNaN;
  EXPECT_FALSE(ProjectEntity(entity, kView, kWidth, kHeight).has_value());
  EXPECT_FALSE(ProjectEntity(BoxAt(Vec3{.x = kDepth, .y = kDepth * kDepth}),
                             kView, kWidth, kHeight)
                   .has_value());
}

}  // namespace
