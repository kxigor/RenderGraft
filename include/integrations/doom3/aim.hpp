#pragma once

#include <chrono>
#include <cstdint>
#include <integrations/doom3/settings.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::doom3 {

class Aim {
 public:
  Aim(const rgf::math::Ray& view, std::uint32_t tracked,
      float coneDegrees = kDefaultAimCone) noexcept;

  void Consider(std::uint32_t identity, const rgf::math::Vec3& eye) noexcept;
  [[nodiscard]] std::uint32_t Target() const noexcept;
  [[nodiscard]] rgf::math::ViewAngles Step(
      std::chrono::milliseconds elapsed) const noexcept;

 private:
  const rgf::math::Ray kView_;
  const std::uint32_t kTracked_;
  const float kConeRadians_;
  std::uint32_t selected_{};
  rgf::math::Angle bestScore_{rgf::math::kHalfTurn};
  rgf::math::ViewAngles correction_{};
};

}  // namespace integrations::doom3
