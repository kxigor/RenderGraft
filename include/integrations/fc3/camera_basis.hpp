#pragma once

#include <rgf/math/vec3.hpp>

namespace rgf::integrations::fc3 {

struct CameraBasis {
  math::Vec3 position{};
  math::Vec3 forward{};
  math::Vec3 upAxis{};
  math::Vec3 right{};
  float fovRadians{};
  float fovHorizontalRadians{};
};

}  // namespace rgf::integrations::fc3
