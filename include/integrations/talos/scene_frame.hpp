#pragma once

#include <cstdint>
#include <rgf/math/aabb.hpp>
#include <rgf/math/matrix4.hpp>
#include <vector>

namespace rgf::integrations::talos {

enum class ObjectKind : std::uint8_t {
  Unknown,
  Mine,
  Turret,
  Jammer,
  Connector,
  CarriableItem,
  Fan,
  Sigil,
  Switch,
  PressurePlate,
  PuzzleArranger
};

struct SceneObject {
  math::Aabb bounds{};
  ObjectKind kind{};
};

struct SceneFrame {
  math::Matrix4 projection{};
  std::vector<SceneObject> objects;
  std::uintptr_t world{};
  std::uintptr_t renderer{};
};

}  // namespace rgf::integrations::talos
