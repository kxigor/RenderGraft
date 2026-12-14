#pragma once

#include <cstdint>
#include <optional>
#include <rgf/integrations/fc3/pawn_info.hpp>
#include <rgf/math/aabb.hpp>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::fc3 {

struct EntityInfo {
  std::uintptr_t address{};
  std::uintptr_t vtable{};
  math::Matrix4 transform{};
  math::Aabb box{};
  std::optional<PawnInfo> pawn;
  std::optional<math::Vec3> head;
  std::optional<math::Vec3> body;
  bool humanoid{};
};

}  // namespace rgf::integrations::fc3
