#pragma once

#include <cstdint>
#include <optional>
#include <rgf/integrations/fc3/aimbot/aimbot.hpp>
#include <rgf/integrations/fc3/camera_basis.hpp>
#include <rgf/integrations/fc3/snapshot.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::fc3::adapter {

[[nodiscard]] std::optional<float> PriorityOf(
    const integrations::fc3::EntityInfo& entity,
    const integrations::fc3::PawnInfo* self) noexcept;

[[nodiscard]] std::optional<aimbot::Target> Pick(
    const integrations::fc3::EntitySnapshot& snapshot,
    const integrations::fc3::CameraBasis& camera) noexcept;

[[nodiscard]] std::uintptr_t CameraState(
    const integrations::fc3::EntitySnapshot& snapshot,
    const math::Vec3& forward) noexcept;

void UpdateReach() noexcept;

}  // namespace rgf::integrations::fc3::adapter
