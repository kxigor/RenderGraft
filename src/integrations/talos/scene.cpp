#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <integrations/talos/internal/layout.hpp>
#include <integrations/talos/module.hpp>
#include <integrations/talos/projection.hpp>
#include <integrations/talos/scene.hpp>
#include <rgf/process/memory.hpp>
#include <string_view>
#include <utility>

namespace integrations::talos {
namespace {

constexpr std::int32_t kMaximumEntities{65536};
constexpr std::int32_t kMaximumHandles{0x1000000};
constexpr std::size_t kClassNameBytes{96};
constexpr float kMaximumCameraDistance{32.0F};
constexpr float kMaximumObjectSpan{256.0F};

[[nodiscard]] std::expected<bool, std::error_code> PrimaryRegion(
    const Module& module, std::uintptr_t renderer) noexcept {
  const auto kRegion{rgf::process::ReadAt<std::uintptr_t>(
      renderer + internal::kRendererRegionOffset)};
  if (!kRegion) {
    return std::unexpected{kRegion.error()};
  }
  if (*kRegion == 0) {
    return false;
  }
  const auto kRectangle{rgf::process::ReadAt<internal::Rectangle>(
      *kRegion + internal::kRegionRectanglesOffset)};
  if (!kRectangle) {
    return std::unexpected{kRectangle.error()};
  }
  const auto kExtent{module.Extent()};
  if (!kExtent) {
    return std::unexpected{kExtent.error()};
  }
  return std::cmp_equal(kRectangle->right - kRectangle->left, kExtent->width) &&
         std::cmp_equal(kRectangle->bottom - kRectangle->top, kExtent->height);
}

[[nodiscard]] std::expected<std::optional<PlayerWorld>, std::error_code>
FindPlayerWorld(std::uintptr_t player, std::uintptr_t expectedTable) noexcept {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(player)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  if (*kTable != expectedTable) {
    return std::nullopt;
  }
  const auto kWorld{rgf::process::ReadAt<std::uintptr_t>(
      player + internal::kEntityWorldOffset)};
  if (!kWorld) {
    return std::unexpected{kWorld.error()};
  }
  if (*kWorld == 0) {
    return std::nullopt;
  }
  const auto kNetwork{rgf::process::ReadAt<std::uintptr_t>(
      *kWorld + internal::kWorldNetworkOffset)};
  if (!kNetwork) {
    return std::unexpected{kNetwork.error()};
  }
  return *kNetwork != 0
             ? std::optional{PlayerWorld{.player = player, .world = *kWorld}}
             : std::nullopt;
}

[[nodiscard]] std::expected<std::optional<PlayerWorld>, std::error_code>
EntryWorld(const internal::PointerArray& registry, std::uint32_t index,
           std::uintptr_t expectedTable) noexcept {
  if (std::cmp_greater_equal(index, registry.count)) {
    return std::nullopt;
  }
  const auto kEntry{rgf::process::ReadAt<internal::RegistryEntry>(
      registry.data + (index * sizeof(internal::RegistryEntry)))};
  if (!kEntry) {
    return std::unexpected{kEntry.error()};
  }
  return kEntry->object != 0
             ? FindPlayerWorld(kEntry->object, expectedTable)
             : std::expected<std::optional<PlayerWorld>, std::error_code>{
                   std::nullopt};
}

[[nodiscard]] std::expected<internal::Placement, std::error_code> Placement(
    std::uintptr_t entity) noexcept {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(entity)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kPlacement{rgf::process::ReadAt<internal::GetPlacementFn>(
      *kTable + (internal::kPlacementSlot * sizeof(std::uintptr_t)))};
  if (!kPlacement) {
    return std::unexpected{kPlacement.error()};
  }
  internal::Placement placement{};
  (*kPlacement)(std::bit_cast<const internal::Entity*>(entity), &placement);
  return placement;
}

[[nodiscard]] std::expected<std::optional<rgf::math::Aabb>, std::error_code>
Bounds(std::uintptr_t entity) noexcept {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(entity)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kGetRenderable{rgf::process::ReadAt<internal::GetRenderableFn>(
      *kTable + (internal::kRenderableSlot * sizeof(std::uintptr_t)))};
  if (!kGetRenderable) {
    return std::unexpected{kGetRenderable.error()};
  }
  const auto* const kRenderable{
      (*kGetRenderable)(std::bit_cast<const internal::Entity*>(entity))};
  if (kRenderable == nullptr) {
    return std::nullopt;
  }
  const auto kRenderTable{rgf::process::ReadAt<std::uintptr_t>(
      std::bit_cast<std::uintptr_t>(kRenderable))};
  if (!kRenderTable) {
    return std::unexpected{kRenderTable.error()};
  }
  const auto kBounds{rgf::process::ReadAt<internal::GetWorldBoundsFn>(
      *kRenderTable + (internal::kWorldBoundsSlot * sizeof(std::uintptr_t)))};
  if (!kBounds) {
    return std::unexpected{kBounds.error()};
  }
  rgf::math::Aabb bounds{};
  (*kBounds)(kRenderable, &bounds);
  return bounds.IsValid(kMaximumObjectSpan) ? std::optional{bounds}
                                            : std::nullopt;
}

[[nodiscard]] ObjectKind Kind(std::string_view name) noexcept {
  if (name == "CMinePuppetEntity") {
    return ObjectKind::Mine;
  }
  if (name == "CAutoTurretEntity") {
    return ObjectKind::Turret;
  }
  if (name == "CJammerItemEntity") {
    return ObjectKind::Jammer;
  }
  if (name == "CCarriableRodItemEntity") {
    return ObjectKind::Connector;
  }
  if (name == "CCarriableItemEntity") {
    return ObjectKind::CarriableItem;
  }
  if (name == "CCarriableFanItemEntity") {
    return ObjectKind::Fan;
  }
  if (name == "CFanEntity") {
    return ObjectKind::Fan;
  }
  if (name == "CTetrominoItemEntity") {
    return ObjectKind::Sigil;
  }
  if (name == "CSwitchEntity") {
    return ObjectKind::Switch;
  }
  if (name == "CPressurePlateEntity") {
    return ObjectKind::PressurePlate;
  }
  if (name == "CPuzzleArrangerEntity") {
    return ObjectKind::PuzzleArranger;
  }
  return ObjectKind::Unknown;
}

[[nodiscard]] std::expected<ObjectKind, std::error_code> ObjectType(
    std::uintptr_t object) {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(object)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kGetClass{rgf::process::ReadAt<internal::GetClassFn>(*kTable)};
  if (!kGetClass) {
    return std::unexpected{kGetClass.error()};
  }
  const auto kClass{
      (*kGetClass)(std::bit_cast<const internal::Entity*>(object))};
  const auto kNamePointer{rgf::process::ReadAt<std::uintptr_t>(
      kClass + internal::kClassNameOffset)};
  if (!kNamePointer) {
    return std::unexpected{kNamePointer.error()};
  }
  const auto kName{
      rgf::process::ReadAt<std::array<char, kClassNameBytes>>(*kNamePointer)};
  if (!kName) {
    return std::unexpected{kName.error()};
  }
  const auto kLength{std::ranges::find(*kName, '\0') - kName->begin()};
  return Kind(
      std::string_view{kName->data(), static_cast<std::size_t>(kLength)});
}

[[nodiscard]] std::expected<std::vector<SceneObject>, std::error_code> Objects(
    std::uintptr_t world) {
  const auto kEntities{rgf::process::ReadAt<internal::PointerArray>(
      world + internal::kWorldEntitiesOffset)};
  if (!kEntities) {
    return std::unexpected{kEntities.error()};
  }
  if (kEntities->count < 0 || kEntities->count > kMaximumEntities ||
      kEntities->capacity < kEntities->count) {
    return std::unexpected{std::make_error_code(std::errc::value_too_large)};
  }
  std::vector<SceneObject> objects;
  for (std::int32_t index{}; index < kEntities->count; ++index) {
    const auto kObject{rgf::process::ReadAt<std::uintptr_t>(
        kEntities->data +
        (static_cast<std::uintptr_t>(index) * sizeof(std::uintptr_t)))};
    if (!kObject) {
      return std::unexpected{kObject.error()};
    }
    const auto kKind{ObjectType(*kObject)};
    if (!kKind) {
      return std::unexpected{kKind.error()};
    }
    if (*kKind == ObjectKind::Unknown) {
      continue;
    }
    const auto kBounds{Bounds(*kObject)};
    if (!kBounds) {
      return std::unexpected{kBounds.error()};
    }
    if (*kBounds) {
      objects.push_back(SceneObject{.bounds = **kBounds, .kind = *kKind});
    }
  }
  return objects;
}

}  // namespace

Scene::Scene(const Module& module) noexcept : kModule_{module} {}

std::expected<std::optional<PlayerWorld>, std::error_code> Scene::World() {
  const auto kRegistry{rgf::process::ReadAt<internal::PointerArray>(
      kModule_.Base() + internal::kHandleRegistryRva)};
  if (!kRegistry) {
    return std::unexpected{kRegistry.error()};
  }
  if (kRegistry->count < 0 || kRegistry->count > kMaximumHandles ||
      kRegistry->capacity < kRegistry->count) {
    return std::unexpected{std::make_error_code(std::errc::value_too_large)};
  }
  const auto kPlayerTable{kModule_.Base() + internal::kPlayerTableRva};
  if (playerIndex_) {
    const auto kWorld{EntryWorld(*kRegistry, *playerIndex_, kPlayerTable)};
    if (!kWorld) {
      return std::unexpected{kWorld.error()};
    }
    if (*kWorld) {
      return *kWorld;
    }
    playerIndex_.reset();
  }
  for (std::int32_t index{}; index < kRegistry->count; ++index) {
    const auto kWorld{EntryWorld(*kRegistry, static_cast<std::uint32_t>(index),
                                 kPlayerTable)};
    if (!kWorld) {
      return std::unexpected{kWorld.error()};
    }
    if (*kWorld) {
      playerIndex_ = static_cast<std::uint32_t>(index);
      return *kWorld;
    }
  }
  return std::nullopt;
}

std::expected<std::optional<SceneFrame>, std::error_code> Scene::Capture(
    const internal::Renderer* renderer) {
  const auto kAddress{std::bit_cast<std::uintptr_t>(renderer)};
  const auto kPrimary{PrimaryRegion(kModule_, kAddress)};
  if (!kPrimary) {
    return std::unexpected{kPrimary.error()};
  }
  if (!*kPrimary) {
    return std::nullopt;
  }
  const auto kCamera{rgf::process::ReadAt<internal::Camera>(
      kAddress + internal::kRendererCameraOffset)};
  if (!kCamera) {
    return std::unexpected{kCamera.error()};
  }
  const auto kProjection{ViewProjection(*kCamera)};
  if (!kProjection) {
    return std::nullopt;
  }
  const auto kWorld{World()};
  if (!kWorld) {
    return std::unexpected{kWorld.error()};
  }
  if (!*kWorld) {
    return std::optional{SceneFrame{}};
  }
  const auto kPlayerPlacement{Placement((*kWorld)->player)};
  if (!kPlayerPlacement) {
    return std::unexpected{kPlayerPlacement.error()};
  }
  const auto kCameraDelta{CameraOrigin(*kCamera) - kPlayerPlacement->position};
  if (kCameraDelta.Dot(kCameraDelta) >
      kMaximumCameraDistance * kMaximumCameraDistance) {
    return std::nullopt;
  }
  auto objects{Objects((*kWorld)->world)};
  if (!objects) {
    return std::unexpected{objects.error()};
  }
  return std::optional{SceneFrame{.projection = *kProjection,
                                  .objects = std::move(*objects),
                                  .world = (*kWorld)->world,
                                  .renderer = kAddress}};
}

}  // namespace integrations::talos
