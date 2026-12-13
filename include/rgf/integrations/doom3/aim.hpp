#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <rgf/integrations/doom3/settings.hpp>
#include <rgf/math/angle.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::doom3 {

class Aim {
 public:
  Aim(const math::Ray& view, std::uint32_t tracked,
      float coneDegrees = kDefaultAimCone) noexcept;

  void Consider(std::uint32_t identity, const math::Vec3& eye) noexcept;
  [[nodiscard]] std::uint32_t Target() const noexcept;
  [[nodiscard]] math::ViewAngles Step(
      std::chrono::milliseconds elapsed) const noexcept;

 private:
  const math::Ray kView_;
  const std::uint32_t kTracked_;
  const float kConeRadians_;
  std::uint32_t selected_{};
  math::Angle bestScore_{math::kHalfTurn};
  math::ViewAngles correction_{};
};

}  // namespace rgf::integrations::doom3
