#pragma once

#include <integrations/talos/internal/camera.hpp>
#include <optional>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::talos {

[[nodiscard]] std::optional<rgf::math::Matrix4> ViewProjection(
    const internal::Camera& camera) noexcept;
[[nodiscard]] rgf::math::Vec3 CameraOrigin(
    const internal::Camera& camera) noexcept;

}  // namespace integrations::talos
