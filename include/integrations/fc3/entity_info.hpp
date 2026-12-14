#pragma once

#include <cstdint>
#include <integrations/fc3/pawn_info.hpp>
#include <optional>
#include <rgf/math/aabb.hpp>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::fc3 {

struct EntityInfo {
  std::uintptr_t address{};
  std::uintptr_t vtable{};
  rgf::math::Matrix4 transform{};
  rgf::math::Aabb box{};
  std::optional<PawnInfo> pawn;
  std::optional<rgf::math::Vec3> head;
  std::optional<rgf::math::Vec3> body;
  bool humanoid{};
};

}  // namespace integrations::fc3
