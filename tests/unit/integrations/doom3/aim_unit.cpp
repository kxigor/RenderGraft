#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <limits>
#include <rgf/integrations/doom3/aim.hpp>
#include <rgf/integrations/doom3/module.hpp>
#include <rgf/math/angle.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/math/vec3.hpp>
#include <system_error>

namespace {

using rgf::integrations::doom3::Aim;
using rgf::math::Radians;
using rgf::math::Ray;
using rgf::math::Vec3;
using namespace std::chrono_literals;

constexpr float kTolerance{0.0001F};
constexpr Vec3 kEast{.x = 1.0F};
constexpr Ray kView{.direction = kEast};
constexpr std::uint32_t kTargetA{1};
constexpr std::uint32_t kTargetB{2};
constexpr std::uint32_t kTargetC{3};
constexpr std::uint32_t kTargetD{4};

[[nodiscard]] Vec3 Direction(float yaw, float pitch) {
  const float kGround{std::cos(Radians(pitch))};
  return Vec3{.x = std::cos(Radians(yaw)) * kGround,
              .y = std::sin(Radians(yaw)) * kGround,
              .z = std::sin(Radians(pitch))};
}

TEST(Doom3Aim, DoesNotReuseThePreviousFramesCorrection) {
  constexpr float kYaw{5.0F};
  Aim previous{kView, 0};
  previous.Consider(kTargetA, Direction(kYaw, 0.0F));
  EXPECT_GT(previous.Step(16ms).yaw, 0.0F);
  const Aim kNext{kView, previous.Target()};
  EXPECT_EQ(kNext.Target(), 0U);
  EXPECT_FLOAT_EQ(kNext.Step(16ms).yaw, 0.0F);
}

TEST(Doom3Aim, RejectsInvalidAndMissingDirections) {
  constexpr float kNaN{std::numeric_limits<float>::quiet_NaN()};
  constexpr float kInfinity{std::numeric_limits<float>::infinity()};
  Aim aim{kView, 0};
  aim.Consider(kTargetA, Vec3{});
  aim.Consider(kTargetB, Vec3{.x = kInfinity});
  aim.Consider(kTargetC, Vec3{.z = kNaN});
  aim.Consider(0, kEast);
  EXPECT_EQ(aim.Target(), 0U);
  Aim noView{Ray{}, 0};
  noView.Consider(1, kEast);
  EXPECT_EQ(noView.Target(), 0U);
}

TEST(Doom3Aim, ChecksTheConeBeforeRetainingATarget) {
  constexpr float kOutside{30.1F};
  constexpr float kDiagonal{22.0F};
  constexpr float kInside{29.9F};
  Aim aim{kView, kTargetA};
  aim.Consider(kTargetA, Direction(kOutside, 0.0F));
  aim.Consider(kTargetB, Direction(kDiagonal, kDiagonal));
  aim.Consider(kTargetC, kEast * -1.0F);
  EXPECT_EQ(aim.Target(), 0U);
  aim.Consider(kTargetD, Direction(kInside, 0.0F));
  EXPECT_EQ(aim.Target(), kTargetD);
}

TEST(Doom3Aim, RanksAngularDistanceIndependentlyOfWorldDistance) {
  constexpr float kNearYaw{3.0F};
  constexpr float kFarYaw{-5.0F};
  constexpr float kWorseYaw{-6.0F};
  Aim aim{kView, 0};
  aim.Consider(kTargetA, Direction(kFarYaw, 0.0F));
  aim.Consider(kTargetB, Direction(kNearYaw, 0.0F) * 100.0F);
  aim.Consider(kTargetC, Direction(kWorseYaw, 0.0F));
  EXPECT_EQ(aim.Target(), kTargetB);
  EXPECT_NEAR(aim.Step(100ms).yaw, Radians(kNearYaw), kTolerance);
}

TEST(Doom3Aim, RetainsACloseMatchRegardlessOfTraversalOrder) {
  constexpr float kTrackedYaw{3.0F};
  constexpr float kChallengerYaw{-2.0F};
  Aim first{kView, kTargetA};
  first.Consider(kTargetA, Direction(kTrackedYaw, 0.0F));
  first.Consider(kTargetB, Direction(kChallengerYaw, 0.0F));
  Aim last{kView, kTargetA};
  last.Consider(kTargetB, Direction(kChallengerYaw, 0.0F));
  last.Consider(kTargetA, Direction(kTrackedYaw, 0.0F));
  EXPECT_EQ(first.Target(), kTargetA);
  EXPECT_EQ(last.Target(), kTargetA);
  last.Consider(kTargetC, Direction(-1.0F, 0.0F));
  EXPECT_EQ(last.Target(), kTargetC);
}

TEST(Doom3Aim, TakesTheShortTurnAcrossTheYawSeam) {
  constexpr float kYaw{179.0F};
  Aim aim{Ray{.direction = Direction(kYaw, 0.0F)}, 0};
  aim.Consider(1, Direction(-kYaw, 0.0F));
  EXPECT_NEAR(aim.Step(20ms).yaw, Radians(2.0F), kTolerance);
}

TEST(Doom3Aim, PreservesYawAtTheVerticalPole) {
  constexpr float kYaw{80.0F};
  constexpr float kPitch{85.0F};
  Aim aim{Ray{.direction = Direction(kYaw, kPitch)}, 0};
  aim.Consider(1, Vec3{.z = 1.0F});
  EXPECT_NEAR(aim.Step(100ms).yaw, 0.0F, kTolerance);
  EXPECT_NEAR(aim.Step(100ms).pitch, Radians(5.0F), kTolerance);
}

TEST(Doom3Aim, BoundsTheCombinedTurnByElapsedGameTime) {
  constexpr float kYaw{-6.0F};
  constexpr float kPitch{8.0F};
  Aim aim{kView, 0};
  aim.Consider(kTargetA, Direction(kYaw, kPitch));
  const auto kStep{aim.Step(16ms)};
  const auto kLonger{aim.Step(32ms)};
  EXPECT_NEAR(std::hypot(kStep.yaw, kStep.pitch), Radians(1.92F), kTolerance);
  EXPECT_NEAR(kLonger.yaw, kStep.yaw * 2.0F, kTolerance);
  EXPECT_NEAR(kLonger.pitch, kStep.pitch * 2.0F, kTolerance);
  EXPECT_FLOAT_EQ(aim.Step(0ms).yaw, 0.0F);
  EXPECT_FLOAT_EQ(aim.Step(-1ms).pitch, 0.0F);
}

TEST(Doom3Aim, StopsAtTheTargetWithoutOvershooting) {
  constexpr float kPitch{-0.5F};
  Aim aim{kView, 0};
  aim.Consider(kTargetA, Direction(0.0F, kPitch));
  const auto kStep{aim.Step(16ms)};
  EXPECT_NEAR(kStep.pitch, Radians(kPitch), kTolerance);
  EXPECT_NEAR(kStep.yaw, 0.0F, kTolerance);
  Aim centred{kView, 0};
  centred.Consider(1, kEast);
  EXPECT_FLOAT_EQ(centred.Step(16ms).yaw, 0.0F);
  EXPECT_FLOAT_EQ(centred.Step(16ms).pitch, 0.0F);
}

TEST(Doom3Aim, UsesTheConfiguredFullConeAndBoundsItsRange) {
  constexpr float kNarrowCone{20.0F};
  constexpr float kWideCone{100.0F};
  constexpr float kYaw{40.0F};
  Aim narrow{kView, 0, kNarrowCone};
  Aim wide{kView, 0, kWideCone};
  narrow.Consider(kTargetA, Direction(kYaw, 0.0F));
  wide.Consider(kTargetA, Direction(kYaw, 0.0F));
  EXPECT_EQ(narrow.Target(), 0U);
  EXPECT_EQ(wide.Target(), kTargetA);
  Aim bounded{kView, 0, std::numeric_limits<float>::infinity()};
  constexpr float kOutside{91.0F};
  bounded.Consider(kTargetB, Direction(kOutside, 0.0F));
  EXPECT_EQ(bounded.Target(), 0U);
}

TEST(Doom3Module, RejectsAnUnsupportedExecutableBeforeInstallingHooks) {
  const auto kModule{rgf::integrations::doom3::Module::Locate()};
  ASSERT_FALSE(kModule.has_value());
  EXPECT_EQ(kModule.error(), std::make_error_code(std::errc::not_supported));
}

}  // namespace
