#include <gtest/gtest.h>

#include <limits>
#include <rgf/integrations/talos/projection.hpp>
#include <rgf/math/screen.hpp>

namespace {

using rgf::integrations::talos::CameraOrigin;
using rgf::integrations::talos::ViewProjection;
using rgf::integrations::talos::internal::Camera;
using rgf::math::Vec3;
using rgf::math::WorldToScreen;

constexpr float kWidth{800.0F};
constexpr float kHeight{600.0F};
constexpr float kHalfWidth{kWidth * 0.5F};
constexpr float kHalfHeight{kHeight * 0.5F};
constexpr float kTolerance{0.01F};
constexpr Vec3 kEye{.x = 100.0F, .y = 200.0F, .z = 300.0F};
constexpr float kDepth{10.0F};
constexpr float kOffset{1.0F};
constexpr Camera kCamera{
    .projection = {.cells = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F,
                             0.0F, 0.0F, -1.0F, -0.1F, 0.0F, 0.0F, -1.0F,
                             0.0F}},
    .view = {1.0, 0.0, 0.0, -100.0, 0.0, 1.0, 0.0, -200.0, 0.0, 0.0, 1.0,
             -300.0}};

TEST(TalosProjection, UsesTheNativeViewOriginAndMatrixStorage) {
  const auto kOrigin{CameraOrigin(kCamera)};
  EXPECT_FLOAT_EQ(kOrigin.x, kEye.x);
  EXPECT_FLOAT_EQ(kOrigin.y, kEye.y);
  EXPECT_FLOAT_EQ(kOrigin.z, kEye.z);
  const auto kProjection{ViewProjection(kCamera)};
  ASSERT_TRUE(kProjection.has_value());
  const auto kCenter{WorldToScreen(
      *kProjection, Vec3{.x = kEye.x, .y = kEye.y, .z = kEye.z - kDepth},
      kWidth, kHeight)};
  const auto kRight{WorldToScreen(
      *kProjection,
      Vec3{.x = kEye.x + kOffset, .y = kEye.y, .z = kEye.z - kDepth}, kWidth,
      kHeight)};
  const auto kUp{WorldToScreen(
      *kProjection,
      Vec3{.x = kEye.x, .y = kEye.y + kOffset, .z = kEye.z - kDepth}, kWidth,
      kHeight)};
  ASSERT_TRUE(kCenter.has_value());
  ASSERT_TRUE(kRight.has_value());
  ASSERT_TRUE(kUp.has_value());
  EXPECT_NEAR(kCenter->x, kHalfWidth, kTolerance);
  EXPECT_NEAR(kCenter->y, kHalfHeight, kTolerance);
  EXPECT_NEAR(kRight->x, 440.0F, kTolerance);
  EXPECT_NEAR(kUp->y, 240.0F, kTolerance);
  EXPECT_FALSE(
      WorldToScreen(*kProjection,
                    Vec3{.x = kEye.x, .y = kEye.y, .z = kEye.z + kDepth},
                    kWidth, kHeight)
          .has_value());
}

TEST(TalosProjection, FollowsNativeCameraRotation) {
  Camera camera{kCamera};
  camera.view = {0.0, 0.0,     -1.0, kEye.z, 0.0, 1.0,
                 0.0, -kEye.y, 1.0,  0.0,    0.0, -kEye.x};
  const auto kOrigin{CameraOrigin(camera)};
  EXPECT_FLOAT_EQ(kOrigin.x, kEye.x);
  EXPECT_FLOAT_EQ(kOrigin.y, kEye.y);
  EXPECT_FLOAT_EQ(kOrigin.z, kEye.z);
  const auto kProjection{ViewProjection(camera)};
  ASSERT_TRUE(kProjection.has_value());
  const auto kCenter{WorldToScreen(
      *kProjection, Vec3{.x = kEye.x - kDepth, .y = kEye.y, .z = kEye.z},
      kWidth, kHeight)};
  ASSERT_TRUE(kCenter.has_value());
  EXPECT_NEAR(kCenter->x, kHalfWidth, kTolerance);
  EXPECT_NEAR(kCenter->y, kHalfHeight, kTolerance);
}

TEST(TalosProjection, RejectsFlatAndNonFiniteRenderState) {
  EXPECT_FALSE(ViewProjection(Camera{}).has_value());
  Camera camera{kCamera};
  camera.view.front() = std::numeric_limits<double>::infinity();
  EXPECT_FALSE(ViewProjection(camera).has_value());
  camera = kCamera;
  camera.projection.cells.front() = std::numeric_limits<float>::quiet_NaN();
  EXPECT_FALSE(ViewProjection(camera).has_value());
}

}  // namespace
