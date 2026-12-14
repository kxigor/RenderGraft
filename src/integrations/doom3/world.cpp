#include <windows.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <expected>
#include <integrations/doom3/aim.hpp>
#include <integrations/doom3/internal/layout.hpp>
#include <integrations/doom3/world.hpp>
#include <optional>
#include <rgf/core/cast.hpp>
#include <rgf/math/angle.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/process/memory.hpp>
#include <system_error>

namespace integrations::doom3 {
namespace {

using internal::Actor;
using internal::Angles;
using internal::Basis;

[[nodiscard]] std::expected<bool, std::error_code> IsLocalPlayer(
    std::uintptr_t base, std::uintptr_t player) noexcept {
  const auto kMultiplayer{
      rgf::process::ReadAt<std::uint8_t>(base + internal::kMultiplayerRva)};
  if (!kMultiplayer) {
    return std::unexpected{kMultiplayer.error()};
  }
  const auto kClient{
      rgf::process::ReadAt<std::int32_t>(base + internal::kLocalClientRva)};
  if (!kClient) {
    return std::unexpected{kClient.error()};
  }
  if (*kMultiplayer != 0 || *kClient < 0 ||
      *kClient >= internal::kMaxEntities) {
    return false;
  }
  const auto kPlayer{rgf::process::ReadAt<std::uint32_t>(
      base + internal::kEntitiesRva +
      (static_cast<std::uintptr_t>(*kClient) * sizeof(std::uint32_t)))};
  if (!kPlayer) {
    return std::unexpected{kPlayer.error()};
  }
  return *kPlayer == player;
}

[[nodiscard]] std::expected<bool, std::error_code> PlayerIsActive(
    std::uintptr_t player) noexcept {
  constexpr std::array kFlags{internal::kObjectiveOffset,
                              internal::kSpectatingOffset};
  for (const auto kOffset : kFlags) {
    const auto kFlag{rgf::process::ReadAt<std::uint8_t>(player + kOffset)};
    if (!kFlag) {
      return std::unexpected{kFlag.error()};
    }
    if (*kFlag != 0) {
      return false;
    }
  }
  constexpr std::array kPointers{internal::kInfluenceOffset,
                                 internal::kPrivateCameraOffset,
                                 internal::kFocusUiOffset};
  for (const auto kOffset : kPointers) {
    const auto kPointer{rgf::process::ReadAt<std::uint32_t>(player + kOffset)};
    if (!kPointer) {
      return std::unexpected{kPointer.error()};
    }
    if (*kPointer != 0) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] std::expected<bool, std::error_code> ViewIsActive(
    std::uintptr_t base, std::uintptr_t player, std::int32_t time) noexcept {
  const auto kCamera{
      rgf::process::ReadAt<std::uint32_t>(base + internal::kCameraRva)};
  if (!kCamera) {
    return std::unexpected{kCamera.error()};
  }
  const auto kCentre{rgf::process::ReadAt<std::array<float, 2>>(
      player + internal::kCentreViewOffset)};
  if (!kCentre) {
    return std::unexpected{kCentre.error()};
  }
  if (*kCamera != 0 ||
      static_cast<float>(time) < kCentre->at(0) + kCentre->at(1)) {
    return false;
  }
  return PlayerIsActive(player);
}

[[nodiscard]] std::expected<std::optional<std::int32_t>, std::error_code>
ActiveTime(const Module& module, std::uintptr_t player) noexcept {
  const auto kControl{rgf::process::ReadAt<internal::PlayerControl>(
      player + internal::kPlayerControlOffset)};
  const auto kState{rgf::process::ReadAt<internal::GameState>(
      module.Base() + internal::kGameStateRva)};
  if (!kControl) {
    return std::unexpected{kControl.error()};
  }
  if (!kState) {
    return std::unexpected{kState.error()};
  }
  if (kControl->noclip != 0 || kState->cinematic != 0) {
    return std::nullopt;
  }
  const auto kActive{ViewIsActive(module.Base(), player, kState->time)};
  if (!kActive) {
    return std::unexpected{kActive.error()};
  }
  return *kActive ? std::optional{kState->time} : std::nullopt;
}

[[nodiscard]] std::expected<std::uint32_t, std::error_code> Identity(
    const Module& module, std::int32_t number) noexcept {
  if (number < 0 || number >= internal::kMaxEntities) {
    return std::unexpected{
        std::make_error_code(std::errc::result_out_of_range)};
  }
  const auto kSpawn{rgf::process::ReadAt<std::uint32_t>(
      module.Base() + internal::kSpawnIdsRva +
      (static_cast<std::uintptr_t>(number) * sizeof(std::uint32_t)))};
  if (!kSpawn) {
    return std::unexpected{kSpawn.error()};
  }
  return (*kSpawn << internal::kEntityNumberBits) |
         static_cast<std::uint32_t>(number);
}

[[nodiscard]] std::expected<float, std::error_code> PitchLimit(
    std::uintptr_t base, std::uintptr_t rva) noexcept {
  const auto kCvar{rgf::process::ReadAt<std::uint32_t>(base + rva)};
  if (!kCvar) {
    return std::unexpected{kCvar.error()};
  }
  return rgf::process::ReadAt<float>(*kCvar + internal::kCvarFloatOffset);
}

[[nodiscard]] std::expected<bool, std::error_code> ApplyStep(
    const Module& module, std::uintptr_t player, const Aim& aim) noexcept {
  auto angles{
      rgf::process::ReadAt<Angles>(player + internal::kViewAnglesOffset)};
  const auto kMin{PitchLimit(module.Base(), internal::kMinPitchRva)};
  const auto kMax{PitchLimit(module.Base(), internal::kMaxPitchRva)};
  if (!angles) {
    return std::unexpected{angles.error()};
  }
  if (!kMin) {
    return std::unexpected{kMin.error()};
  }
  if (!kMax) {
    return std::unexpected{kMax.error()};
  }
  if (!std::isfinite(*kMin) || !std::isfinite(*kMax) || *kMin > *kMax ||
      !std::isfinite(angles->pitch) || !std::isfinite(angles->yaw)) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  constexpr std::chrono::milliseconds kGameTick{16};
  const rgf::math::ViewAngles kStep{aim.Step(kGameTick)};
  if (std::hypot(kStep.yaw, kStep.pitch) <= 0.0F) {
    return false;
  }
  angles->yaw = rgf::math::Degrees(
      rgf::math::WrapAngle(rgf::math::Radians(angles->yaw) + kStep.yaw));
  angles->pitch =
      std::clamp(angles->pitch - rgf::math::Degrees(kStep.pitch), *kMin, *kMax);
  const auto kWritten{
      rgf::process::WriteAt(player + internal::kViewAnglesOffset, *angles)};
  if (!kWritten) {
    return std::unexpected{kWritten.error()};
  }
  return true;
}

}  // namespace

World::World(const Module& module, HWND window,
             const Settings& settings) noexcept
    : kModule_{module}, kWindow_{window}, kSettings_{settings} {}

std::expected<void, std::error_code> World::Collect(
    Actor* player, const rgf::math::Vec3& origin, const Basis& gravity,
    Aim& aim, FrameStats& stats) const noexcept {
  const std::uintptr_t kHead{rgf::core::PointerCast<std::uintptr_t>(player) +
                             internal::kEnemyListOffset};
  const auto kHeadLink{rgf::process::ReadAt<internal::Link>(kHead)};
  if (!kHeadLink) {
    return std::unexpected{kHeadLink.error()};
  }
  std::uintptr_t node{kHeadLink->next};
  while (node != kHead) {
    if (stats.candidates >=
        static_cast<std::uint32_t>(internal::kMaxEntities)) {
      return std::unexpected{std::make_error_code(std::errc::too_many_links)};
    }
    const auto kLink{rgf::process::ReadAt<internal::Link>(node)};
    if (!kLink) {
      return std::unexpected{kLink.error()};
    }
    if (kLink->head != kHead || kLink->owner == 0) {
      return std::unexpected{std::make_error_code(std::errc::bad_address)};
    }
    const auto kEntity{
        rgf::process::ReadAt<internal::EntityState>(kLink->owner)};
    if (!kEntity) {
      return std::unexpected{kEntity.error()};
    }
    ++stats.candidates;
    const auto* const kActor{
        std::bit_cast<const Actor*>(static_cast<std::uintptr_t>(kLink->owner))};
    if (kEntity->health > 0 && (kEntity->flags & internal::kHiddenFlag) == 0 &&
        kModule_.CanSee(player, kActor)) {
      const auto kIdentity{Identity(kModule_, kEntity->number)};
      if (!kIdentity) {
        return std::unexpected{kIdentity.error()};
      }
      ++stats.visible;
      aim.Consider(*kIdentity, gravity.Project(kModule_.Eye(kActor) - origin));
    }
    node = kLink->next;
  }
  return {};
}

std::expected<FrameStats, std::error_code> World::Update(
    Actor* player) noexcept {
  FrameStats stats{};
  const std::uint32_t kTracked{tracked_};
  tracked_ = 0;
  const std::uintptr_t kPlayer{rgf::core::PointerCast<std::uintptr_t>(player)};
  const auto kLocal{IsLocalPlayer(kModule_.Base(), kPlayer)};
  if (!kLocal) {
    return std::unexpected{kLocal.error()};
  }
  if (!*kLocal) {
    return stats;
  }
  stats.player = static_cast<std::uint32_t>(kPlayer);
  if (GetForegroundWindow() != kWindow_ || !kSettings_.aim.load() ||
      kSettings_.menu.load()) {
    return stats;
  }
  const auto kHeld{kModule_.Mouse4Held()};
  if (!kHeld) {
    return std::unexpected{kHeld.error()};
  }
  stats.held = *kHeld;
  if (!stats.held) {
    return stats;
  }
  const auto kTime{ActiveTime(kModule_, kPlayer)};
  if (!kTime) {
    return std::unexpected{kTime.error()};
  }
  if (!*kTime) {
    return stats;
  }
  return AimAt(player, **kTime, kTracked, stats);
}

std::expected<FrameStats, std::error_code> World::AimAt(
    Actor* player, std::int32_t time, std::uint32_t tracked,
    FrameStats stats) noexcept {
  const std::uintptr_t kPlayer{rgf::core::PointerCast<std::uintptr_t>(player)};
  const auto kGravity{
      rgf::process::ReadAt<Basis>(kPlayer + internal::kGravityBasisOffset)};
  if (!kGravity) {
    return std::unexpected{kGravity.error()};
  }
  rgf::math::Vec3 origin{};
  Basis axis{};
  kModule_.View(player, origin, axis);
  Aim aim{rgf::math::Ray{.direction = kGravity->Project(axis.axes.at(0))},
          time > previousTime_ ? tracked : 0, kSettings_.aimCone.load()};
  previousTime_ = time;
  const auto kCollected{Collect(player, origin, *kGravity, aim, stats)};
  if (!kCollected) {
    return std::unexpected{kCollected.error()};
  }
  tracked_ = aim.Target();
  stats.target = tracked_;
  if (tracked_ != 0) {
    const auto kApplied{ApplyStep(kModule_, kPlayer, aim)};
    if (!kApplied) {
      return std::unexpected{kApplied.error()};
    }
    stats.corrected = *kApplied;
  }
  return stats;
}

}  // namespace integrations::doom3
