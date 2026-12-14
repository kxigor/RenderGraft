#pragma once

#include <cstdint>
#include <optional>
#include <rgf/integrations/fc3/reach.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::fc3 {

[[nodiscard]] std::optional<int> TraceSegment(
    const math::Vec3& from, const math::Vec3& target) noexcept;

struct TraceHit {
  math::Vec3 point{};
};

struct TraceAnswer {
  std::uint32_t hits{};
  TraceHit first{};
};

[[nodiscard]] std::optional<TraceAnswer> TraceLook(int query) noexcept;

}  // namespace rgf::integrations::fc3
