#pragma once

#include <cstdint>
#include <expected>
#include <integrations/talos/scene_frame.hpp>
#include <optional>
#include <rgf/render/frame.hpp>
#include <system_error>

namespace integrations::talos {

struct PlayerWorld {
  std::uintptr_t player{};
  std::uintptr_t world{};
};

struct SceneProfile {
  using PositionFn = std::expected<rgf::math::Vec3, std::error_code> (*)(
      std::uintptr_t entity) noexcept;
  using BoundsFn =
      std::expected<std::optional<rgf::math::Aabb>, std::error_code> (*)(
          std::uintptr_t entity) noexcept;

  std::uintptr_t handleRegistryRva{};
  std::uintptr_t playerTableRva{};
  std::uintptr_t entityWorldOffset{};
  std::uintptr_t worldEntitiesOffset{};
  std::uintptr_t worldNetworkOffset{};
  std::uintptr_t classNameOffset{};
  std::uintptr_t rendererCameraOffset{};
  std::uintptr_t rendererRegionOffset{};
  std::uintptr_t regionRectanglesOffset{};
  bool scaledRegions{};
  float minimumFarPlane{};
  PositionFn position{};
  BoundsFn bounds{};
};

class Scene {
 public:
  Scene(std::uintptr_t base, const SceneProfile& profile) noexcept;

  [[nodiscard]] std::expected<std::optional<SceneFrame>, std::error_code>
  Capture(std::uintptr_t renderer, rgf::render::SurfaceSize surface);

 private:
  [[nodiscard]] std::expected<std::optional<PlayerWorld>, std::error_code>
  World();

  const std::uintptr_t kBase_;
  const SceneProfile& kProfile_;
  std::optional<std::uint32_t> playerIndex_;
};

}  // namespace integrations::talos
