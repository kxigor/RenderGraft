#pragma once

#include <cstdint>
#include <rgf/math/vec3.hpp>

namespace integrations::fc3 {

void ObserveReach(std::uintptr_t entity, const rgf::math::Vec3& eye,
                  const rgf::math::Vec3& point, std::uint64_t frame) noexcept;

[[nodiscard]] float ReachOf(std::uintptr_t entity) noexcept;

}  // namespace integrations::fc3
