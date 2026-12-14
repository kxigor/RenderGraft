#include <algorithm>
#include <chrono>
#include <cmath>
#include <rgf/integrations/doom3/aim.hpp>
#include <rgf/math/angle.hpp>
#include <rgf/math/direction.hpp>

namespace rgf::integrations::doom3 {
namespace {

constexpr float kRetentionRadians{math::Radians(1.5F)};
constexpr float kRadiansPerSecond{math::Radians(120.0F)};

}  // namespace

Aim::Aim(const math::Ray& view, std::uint32_t tracked,
         float coneDegrees) noexcept
    : kView_{view},
      kTracked_{tracked},
      kConeRadians_{math::Radians(
          std::clamp(coneDegrees, kMinimumAimCone, kMaximumAimCone) *
          math::kHalf)} {}

void Aim::Consider(std::uint32_t identity, const math::Vec3& eye) noexcept {
  const math::Vec3 kOffset{eye - kView_.origin};
  if (identity == 0 || !kOffset.IsFinite() || !kView_.direction.IsFinite()) {
    return;
  }
  const math::Angle kError{math::AngleBetween(kView_.direction, kOffset)};
  if (!(kError.radians <= kConeRadians_)) {
    return;
  }
  const math::Angle kScore{kError.radians -
                           (identity == kTracked_ ? kRetentionRadians : 0.0F)};
  if (kScore >= bestScore_) {
    return;
  }
  const math::ViewAngles kFrom{math::AnglesOf(kView_.direction)};
  math::ViewAngles target{math::AnglesOf(kOffset)};
  if (std::hypot(kOffset.x, kOffset.y) <= 0.0F) {
    target.yaw = kFrom.yaw;
  }
  selected_ = identity;
  bestScore_ = kScore;
  correction_ = math::Difference(kFrom, target);
}

std::uint32_t Aim::Target() const noexcept { return selected_; }

math::ViewAngles Aim::Step(std::chrono::milliseconds elapsed) const noexcept {
  const float kLength{std::hypot(correction_.yaw, correction_.pitch)};
  if (kLength <= 0.0F || elapsed <= std::chrono::milliseconds::zero()) {
    return {};
  }
  const float kSeconds{std::chrono::duration<float>{elapsed}.count()};
  return math::Share(correction_, kRadiansPerSecond * kSeconds / kLength);
}

}  // namespace rgf::integrations::doom3
