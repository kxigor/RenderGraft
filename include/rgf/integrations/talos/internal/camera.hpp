#pragma once

#include <array>
#include <cstddef>
#include <rgf/math/matrix4.hpp>

namespace rgf::integrations::talos::internal {

inline constexpr std::size_t kViewCells{12};

struct Camera {
  math::Matrix4 projection{};
  std::array<double, kViewCells> view{};
};

inline constexpr std::size_t kCameraViewOffset{0x40};
static_assert(offsetof(Camera, view) == kCameraViewOffset);

}  // namespace rgf::integrations::talos::internal
