#pragma once

#include <cstdint>
#include <integrations/fc3/aimbot/aimbot.hpp>
#include <integrations/fc3/camera_basis.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <optional>
#include <rgf/math/vec3.hpp>

namespace integrations::fc3::adapter {

[[nodiscard]] std::optional<float> PriorityOf(
    const integrations::fc3::EntityInfo& entity,
    const integrations::fc3::PawnInfo* self) noexcept;

[[nodiscard]] std::optional<rgf::aimbot::Target> Pick(
    const integrations::fc3::EntitySnapshot& snapshot,
    const integrations::fc3::CameraBasis& camera) noexcept;

[[nodiscard]] std::uintptr_t CameraState(
    const integrations::fc3::EntitySnapshot& snapshot,
    const rgf::math::Vec3& forward) noexcept;

void UpdateReach() noexcept;

}  // namespace integrations::fc3::adapter
