#pragma once

#include <cstdint>
#include <integrations/fc3/reach.hpp>
#include <optional>
#include <rgf/math/vec3.hpp>

namespace integrations::fc3 {

[[nodiscard]] std::optional<int> TraceSegment(
    const rgf::math::Vec3& from, const rgf::math::Vec3& target) noexcept;

struct TraceHit {
  rgf::math::Vec3 point{};
};

struct TraceAnswer {
  std::uint32_t hits{};
  TraceHit first{};
};

[[nodiscard]] std::optional<TraceAnswer> TraceLook(int query) noexcept;

}  // namespace integrations::fc3
