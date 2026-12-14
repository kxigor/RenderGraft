#pragma once

#include <cstdint>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::fc3 {

void ObserveReach(std::uintptr_t entity, const math::Vec3& eye,
                  const math::Vec3& point, std::uint64_t frame) noexcept;

[[nodiscard]] float ReachOf(std::uintptr_t entity) noexcept;

}  // namespace rgf::integrations::fc3
