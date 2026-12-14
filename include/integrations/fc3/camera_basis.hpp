#pragma once

#include <rgf/math/vec3.hpp>

namespace integrations::fc3 {

struct CameraBasis {
  rgf::math::Vec3 position{};
  rgf::math::Vec3 forward{};
  rgf::math::Vec3 upAxis{};
  rgf::math::Vec3 right{};
  float fovRadians{};
  float fovHorizontalRadians{};
};

}  // namespace integrations::fc3
