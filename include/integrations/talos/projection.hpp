#pragma once

#include <integrations/talos/internal/camera.hpp>
#include <optional>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::talos {

[[nodiscard]] std::optional<math::Matrix4> ViewProjection(
    const internal::Camera& camera) noexcept;
[[nodiscard]] math::Vec3 CameraOrigin(const internal::Camera& camera) noexcept;

}  // namespace rgf::integrations::talos
