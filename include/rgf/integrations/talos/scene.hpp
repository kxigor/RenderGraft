#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <rgf/integrations/talos/internal/layout.hpp>
#include <rgf/integrations/talos/module.hpp>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>
#include <system_error>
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

struct PlayerWorld {
  std::uintptr_t player{};
  std::uintptr_t world{};
};

struct SceneFrame {
  math::Matrix4 projection{};
  std::vector<SceneObject> objects;
  std::uintptr_t world{};
  std::uintptr_t renderer{};
};

class Scene {
 public:
  explicit Scene(const Module& module) noexcept;

  [[nodiscard]] std::expected<std::optional<SceneFrame>, std::error_code>
  Capture(const internal::Renderer* renderer);

 private:
  [[nodiscard]] std::expected<std::optional<PlayerWorld>, std::error_code>
  World();

  const Module& kModule_;
  std::optional<std::uint32_t> playerIndex_;
};

}  // namespace rgf::integrations::talos
