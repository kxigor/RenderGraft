#pragma once

#include <cstdint>
#include <expected>
#include <integrations/fc3/entity_info.hpp>
#include <integrations/fc3/rejection.hpp>
#include <optional>
#include <rgf/math/aabb.hpp>
#include <rgf/math/matrix4.hpp>

namespace integrations::fc3 {

// Exactly what an entity's memory holds, before anything has been decided about
// it. Reading and judging are separate because the read is what fails when the
// address is not memory at all, while the judgement is a pure question about
// bytes already in hand.
struct RawEntity {
  std::uintptr_t address{};
  std::uintptr_t vtable{};
  rgf::math::Matrix4 transform{};
  rgf::math::Aabb box{};
};

[[nodiscard]] std::optional<RawEntity> ReadEntity(
    std::uintptr_t address) noexcept;

// Touches no memory: everything it decides on is in raw.
[[nodiscard]] std::expected<EntityInfo, Rejection> Classify(
    const RawEntity& raw) noexcept;

}  // namespace integrations::fc3
