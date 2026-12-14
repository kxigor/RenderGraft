#include <algorithm>
#include <chrono>
#include <cmath>
#include <integrations/doom3/aim.hpp>
#include <rgf/math/angle.hpp>
#include <rgf/math/direction.hpp>

namespace integrations::doom3 {
namespace {

constexpr float kRetentionRadians{rgf::math::Radians(1.5F)};
constexpr float kRadiansPerSecond{rgf::math::Radians(120.0F)};

}  // namespace

Aim::Aim(const rgf::math::Ray& view, std::uint32_t tracked,
         float coneDegrees) noexcept
    : kView_{view},
      kTracked_{tracked},
      kConeRadians_{rgf::math::Radians(
          std::clamp(coneDegrees, kMinimumAimCone, kMaximumAimCone) *
          rgf::math::kHalf)} {}

void Aim::Consider(std::uint32_t identity,
                   const rgf::math::Vec3& eye) noexcept {
  const rgf::math::Vec3 kOffset{eye - kView_.origin};
  if (identity == 0 || !kOffset.IsFinite() || !kView_.direction.IsFinite()) {
    return;
  }
  const rgf::math::Angle kError{
      rgf::math::AngleBetween(kView_.direction, kOffset)};
  if (!(kError.radians <= kConeRadians_)) {
    return;
  }
  const rgf::math::Angle kScore{
      kError.radians - (identity == kTracked_ ? kRetentionRadians : 0.0F)};
  if (kScore >= bestScore_) {
    return;
  }
  const rgf::math::ViewAngles kFrom{rgf::math::AnglesOf(kView_.direction)};
  rgf::math::ViewAngles target{rgf::math::AnglesOf(kOffset)};
  if (std::hypot(kOffset.x, kOffset.y) <= 0.0F) {
    target.yaw = kFrom.yaw;
  }
  selected_ = identity;
  bestScore_ = kScore;
  correction_ = rgf::math::Difference(kFrom, target);
}

std::uint32_t Aim::Target() const noexcept { return selected_; }

rgf::math::ViewAngles Aim::Step(
    std::chrono::milliseconds elapsed) const noexcept {
  const float kLength{std::hypot(correction_.yaw, correction_.pitch)};
  if (kLength <= 0.0F || elapsed <= std::chrono::milliseconds::zero()) {
    return {};
  }
  const float kSeconds{std::chrono::duration<float>{elapsed}.count()};
  return rgf::math::Share(correction_, kRadiansPerSecond * kSeconds / kLength);
}

}  // namespace integrations::doom3
