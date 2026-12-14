#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <integrations/doom3/internal/layout.hpp>
#include <integrations/doom3/module.hpp>
#include <integrations/doom3/scene.hpp>
#include <rgf/core/cast.hpp>
#include <rgf/process/memory.hpp>
#include <system_error>
#include <utility>

namespace integrations::doom3 {
namespace {

using internal::Actor;
using internal::Physics;
using GetBoundsFn = const rgf::math::Aabb*(RGF_ENGINE_CALL*)(const Physics*,
                                                             std::uintptr_t,
                                                             std::int32_t);
using GetOriginFn = const rgf::math::Vec3*(RGF_ENGINE_CALL*)(const Physics*,
                                                             std::uintptr_t,
                                                             std::int32_t);
using GetAxisFn = const internal::Basis*(RGF_ENGINE_CALL*)(const Physics*,
                                                           std::uintptr_t,
                                                           std::int32_t);

struct PhysicsTable {
  std::array<std::uint32_t, internal::kPhysicsBoundsSlot> preceding{};
  std::uint32_t bounds{};
  std::array<std::uint32_t,
             internal::kPhysicsOriginSlot - internal::kPhysicsBoundsSlot - 1>
      middle{};
  std::uint32_t origin{};
  std::uint32_t axis{};
};

static_assert(offsetof(PhysicsTable, axis) ==
              internal::kPhysicsAxisSlot * sizeof(std::uint32_t));

[[nodiscard]] std::expected<std::string, std::error_code> EntityName(
    std::uintptr_t actor) {
  const auto kAddress{
      rgf::process::ReadAt<std::uint32_t>(actor + internal::kNameOffset)};
  if (!kAddress) {
    return std::unexpected{kAddress.error()};
  }
  constexpr std::size_t kNameCapacity{64};
  const auto kText{
      rgf::process::ReadAt<std::array<char, kNameCapacity>>(*kAddress)};
  if (!kText) {
    return std::unexpected{kText.error()};
  }
  return std::string{kText->begin(), std::ranges::find(*kText, '\0')};
}

[[nodiscard]] std::expected<void, std::error_code> Geometry(
    std::uintptr_t actor, EspEntity& entity) {
  const auto kPhysics{
      rgf::process::ReadAt<std::uint32_t>(actor + internal::kPhysicsOffset)};
  if (!kPhysics) {
    return std::unexpected{kPhysics.error()};
  }
  const auto kTable{rgf::process::ReadAt<std::uint32_t>(*kPhysics)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kMethods{rgf::process::ReadAt<PhysicsTable>(*kTable)};
  if (!kMethods) {
    return std::unexpected{kMethods.error()};
  }
  const auto* const kObject{
      std::bit_cast<const Physics*>(static_cast<std::uintptr_t>(*kPhysics))};
  const auto kBounds{std::bit_cast<GetBoundsFn>(
      static_cast<std::uintptr_t>(kMethods->bounds))};
  const auto kOrigin{std::bit_cast<GetOriginFn>(
      static_cast<std::uintptr_t>(kMethods->origin))};
  const auto kAxis{
      std::bit_cast<GetAxisFn>(static_cast<std::uintptr_t>(kMethods->axis))};
  entity.bounds = *kBounds(kObject, 0, -1);
  entity.origin = *kOrigin(kObject, 0, 0);
  entity.axis = *kAxis(kObject, 0, 0);
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CollectEntities(
    const Module& module, const Actor* player, SceneFrame& frame) {
  const auto kEntities{
      rgf::process::ReadAt<std::array<std::uint32_t, internal::kMaxEntities>>(
          module.Base() + internal::kEntitiesRva)};
  if (!kEntities) {
    return std::unexpected{kEntities.error()};
  }
  for (const auto kAddress : *kEntities) {
    if (kAddress == 0) {
      continue;
    }
    const auto kState{rgf::process::ReadAt<internal::EntityState>(kAddress)};
    if (!kState) {
      return std::unexpected{kState.error()};
    }
    if (kState->health <= 0 || (kState->flags & internal::kHiddenFlag) != 0) {
      continue;
    }
    const auto* const kActor{
        std::bit_cast<const Actor*>(static_cast<std::uintptr_t>(kAddress))};
    const auto kHostile{module.Hostile(kActor, player)};
    if (!kHostile) {
      return std::unexpected{kHostile.error()};
    }
    if (!*kHostile) {
      continue;
    }
    EspEntity entity{.health = kState->health,
                     .visible = module.CanSee(player, kActor)};
    auto name{EntityName(kAddress)};
    const auto kGeometry{Geometry(kAddress, entity)};
    if (!name || !kGeometry) {
      return std::unexpected{name ? kGeometry.error() : name.error()};
    }
    entity.name = std::move(*name);
    frame.entities.push_back(std::move(entity));
  }
  return {};
}

[[nodiscard]] std::expected<std::uint32_t, std::error_code> ScenePlayer(
    const Module& module, std::int32_t client) {
  const auto kMultiplayer{rgf::process::ReadAt<std::uint8_t>(
      module.Base() + internal::kMultiplayerRva)};
  const auto kLocal{rgf::process::ReadAt<std::int32_t>(
      module.Base() + internal::kLocalClientRva)};
  if (!kMultiplayer || !kLocal) {
    return std::unexpected{kLocal ? kMultiplayer.error() : kLocal.error()};
  }
  if (*kMultiplayer != 0 || client != *kLocal || client < 0 ||
      client >= internal::kMaxEntities) {
    return 0;
  }
  return rgf::process::ReadAt<std::uint32_t>(
      module.Base() + internal::kEntitiesRva +
      (static_cast<std::uintptr_t>(client) * sizeof(std::uint32_t)));
}

[[nodiscard]] std::expected<bool, std::error_code> SceneIsActive(
    const Module& module, std::uintptr_t player) {
  const auto kState{rgf::process::ReadAt<internal::GameState>(
      module.Base() + internal::kGameStateRva)};
  const auto kObjective{
      rgf::process::ReadAt<std::uint8_t>(player + internal::kObjectiveOffset)};
  const auto kHealth{rgf::process::ReadAt<std::int32_t>(
      player + internal::kEntityHealthOffset)};
  if (!kState) {
    return std::unexpected{kState.error()};
  }
  if (!kObjective || !kHealth) {
    return std::unexpected{kHealth ? kObjective.error() : kHealth.error()};
  }
  return kState->cinematic == 0 && *kObjective == 0 && *kHealth > 0;
}

}  // namespace

std::expected<SceneFrame, std::error_code> CaptureScene(const Module& module,
                                                        std::int32_t client) {
  SceneFrame frame{};
  const auto kPlayer{ScenePlayer(module, client)};
  if (!kPlayer) {
    return std::unexpected{kPlayer.error()};
  }
  if (*kPlayer == 0) {
    return frame;
  }
  const auto kActive{SceneIsActive(module, *kPlayer)};
  if (!kActive) {
    return std::unexpected{kActive.error()};
  }
  if (!*kActive) {
    return frame;
  }
  const auto kView{rgf::process::ReadAt<std::uint32_t>(
      *kPlayer + internal::kRenderViewOffset)};
  if (!kView) {
    return std::unexpected{kView.error()};
  }
  if (*kView == 0) {
    return frame;
  }
  const auto kCamera{rgf::process::ReadAt<internal::RenderView>(*kView)};
  if (!kCamera) {
    return std::unexpected{kCamera.error()};
  }
  frame.view = *kCamera;
  const auto kCollected{CollectEntities(
      module,
      std::bit_cast<const Actor*>(static_cast<std::uintptr_t>(*kPlayer)),
      frame)};
  if (!kCollected) {
    return std::unexpected{kCollected.error()};
  }
  frame.captured = std::chrono::steady_clock::now();
  return frame;
}

}  // namespace integrations::doom3
