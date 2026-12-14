#pragma once

#include <optional>
#include <rgf/integrations/talos/internal/layout.hpp>
#include <rgf/math/matrix4.hpp>

namespace rgf::integrations::talos {

[[nodiscard]] std::optional<math::Matrix4> ViewProjection(
    const internal::Camera& camera) noexcept;
[[nodiscard]] math::Vec3 CameraOrigin(const internal::Camera& camera) noexcept;

}  // namespace rgf::integrations::talos
