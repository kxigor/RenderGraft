#include "scene.hpp"

#include <bit>
#include <integrations/talos/linux/layout.hpp>
#include <rgf/process/memory.hpp>

namespace integrations::talos::linux_profile {
namespace {
[[nodiscard]] std::expected<rgf::math::Vec3, std::error_code> Position(
    std::uintptr_t entity) noexcept {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(entity)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kPlacement{rgf::process::ReadAt<GetPlacementFn>(
      *kTable + (kPlacementSlot * sizeof(std::uintptr_t)))};
  if (!kPlacement) {
    return std::unexpected{kPlacement.error()};
  }
  Placement placement;
  (*kPlacement)(&placement, std::bit_cast<const Entity*>(entity));
  return placement.position;
}

[[nodiscard]] std::expected<std::optional<rgf::math::Aabb>, std::error_code>
Bounds(std::uintptr_t entity) noexcept {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(entity)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kGetRenderable{rgf::process::ReadAt<GetRenderableFn>(
      *kTable + (kRenderableSlot * sizeof(std::uintptr_t)))};
  if (!kGetRenderable) {
    return std::unexpected{kGetRenderable.error()};
  }
  const auto* const kRenderable{
      (*kGetRenderable)(std::bit_cast<const Entity*>(entity))};
  if (kRenderable == nullptr) {
    return std::nullopt;
  }
  const auto kRenderTable{rgf::process::ReadAt<std::uintptr_t>(
      std::bit_cast<std::uintptr_t>(kRenderable))};
  if (!kRenderTable) {
    return std::unexpected{kRenderTable.error()};
  }
  const auto kBounds{rgf::process::ReadAt<GetWorldBoundsFn>(
      *kRenderTable + (kWorldBoundsSlot * sizeof(std::uintptr_t)))};
  if (!kBounds) {
    return std::unexpected{kBounds.error()};
  }
  rgf::math::Aabb bounds;
  (*kBounds)(&bounds, kRenderable);
  return std::optional{bounds};
}

}  // namespace

const SceneProfile& GetSceneProfile() noexcept {
  static constexpr SceneProfile kProfile{
      .handleRegistryRva = kHandleRegistryRva,
      .playerTableRva = kPlayerTableRva,
      .entityWorldOffset = kEntityWorldOffset,
      .worldEntitiesOffset = kWorldEntitiesOffset,
      .worldNetworkOffset = kWorldNetworkOffset,
      .classNameOffset = kClassNameOffset,
      .rendererCameraOffset = kRendererCameraOffset,
      .rendererRegionOffset = kRendererRegionOffset,
      .regionRectanglesOffset = kRegionRectanglesOffset,
      .scaledRegions = true,
      .minimumFarPlane = kMinimumWorldFarPlane,
      .position = &Position,
      .bounds = &Bounds};
  return kProfile;
}
}  // namespace integrations::talos::linux_profile
