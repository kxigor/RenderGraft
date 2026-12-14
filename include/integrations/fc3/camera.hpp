#pragma once

#include <cstdint>
#include <expected>
#include <integrations/fc3/camera_basis.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/math/vec3.hpp>
#include <system_error>

namespace integrations::fc3 {

[[nodiscard]] std::expected<CameraBasis, std::error_code> ReadCamera() noexcept;

[[nodiscard]] rgf::math::ViewAngles ViewAnglesTo(
    const rgf::math::Vec3& direction) noexcept;

[[nodiscard]] std::optional<std::uintptr_t> FindViewAngles(
    std::uintptr_t playerEntity, const rgf::math::Vec3& forward) noexcept;

[[nodiscard]] bool ReproducesTheView(std::uintptr_t state,
                                     const rgf::math::Vec3& forward) noexcept;

[[nodiscard]] std::optional<rgf::math::ViewAngles> ReadViewAngles(
    std::uintptr_t state) noexcept;

bool WriteViewAngles(std::uintptr_t state,
                     const rgf::math::ViewAngles& angles) noexcept;

}  // namespace integrations::fc3
