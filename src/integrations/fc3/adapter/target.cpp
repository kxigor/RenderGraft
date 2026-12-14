#include "target.hpp"

#include <cstdint>
#include <expected>
#include <integrations/fc3/aimbot/aimbot.hpp>
#include <integrations/fc3/camera.hpp>
#include <integrations/fc3/reach.hpp>
#include <integrations/fc3/settings.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/math/direction.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/math/vec3.hpp>
#include <system_error>

#include "internal/kind.hpp"

namespace integrations::fc3::adapter {

namespace {

[[nodiscard]] std::uintptr_t& CameraStateCache() noexcept {
  static std::uintptr_t state{0};
  return state;
}

[[nodiscard]] std::optional<float> Ranked(bool wanted,
                                          float priority) noexcept {
  return wanted ? std::optional<float>{priority} : std::nullopt;
}

[[nodiscard]] std::optional<float> WantedKind(
    integrations::fc3::Kind kind) noexcept {
  using integrations::fc3::Kind;

  const rgf::config::Settings& kSettings{rgf::config::Current()};
  switch (kind) {
    case Kind::Enemy:
      return Ranked(kSettings.aimEnemies.load(),
                    kSettings.aimPriorityEnemies.load());
    case Kind::Predator:
    case Kind::Animal:
      return Ranked(kSettings.fc3.aimAnimals.load(),
                    kSettings.fc3.aimPriorityAnimals.load());
    case Kind::Bird:
      return Ranked(kSettings.fc3.aimBirds.load(),
                    kSettings.fc3.aimPriorityBirds.load());
    case Kind::Vehicle:
      return Ranked(kSettings.fc3.aimVehicles.load(),
                    kSettings.fc3.aimPriorityVehicles.load());
    case Kind::Self:
    case Kind::Ally:
    case Kind::Civilian:
    case Kind::Prop:
    default:
      return std::nullopt;
  }
}

[[nodiscard]] rgf::aimbot::Choice ChoiceFromSettings() noexcept {
  const rgf::config::Settings& kSettings{rgf::config::Current()};

  return rgf::aimbot::Choice{
      rgf::aimbot::Limits{
          /*maxDistance = */ kSettings.aimRange.load(),
          /*maxError    = */ rgf::math::Angle{rgf::math::HalfAngle(
              kSettings.aimConeDegrees.load())}},
      rgf::aimbot::Weights{/*aim      = */ kSettings.aimWeightAim.load(),
                           /*distance = */ kSettings.aimWeightDistance.load(),
                           /*priority = */ kSettings.aimWeightPriority.load(),
                           /*reach    = */ kSettings.aimWeightReach.load()}};
}

[[nodiscard]] std::optional<rgf::aimbot::Ranking> RankAgainstSettings(
    const integrations::fc3::EntityInfo& entity,
    const integrations::fc3::PawnInfo* self) noexcept {
  const std::optional<float> kPriority{PriorityOf(entity, self)};
  if (!kPriority) {
    return std::nullopt;
  }

  return std::optional<rgf::aimbot::Ranking>{rgf::aimbot::Ranking{
      /*priority = */ *kPriority,
      /*reach    = */ integrations::fc3::ReachOf(entity.address)}};
}

[[nodiscard]] rgf::math::Ray ViewOf(
    const integrations::fc3::CameraBasis& camera) noexcept {
  return rgf::math::Ray{.origin = camera.position, .direction = camera.forward};
}

}  // namespace

std::optional<float> PriorityOf(
    const integrations::fc3::EntityInfo& entity,
    const integrations::fc3::PawnInfo* self) noexcept {
  if (!entity.pawn || entity.pawn->dead) {
    return std::nullopt;
  }

  return WantedKind(integrations::fc3::KindOf(entity, self));
}

std::optional<rgf::aimbot::Target> Pick(
    const integrations::fc3::EntitySnapshot& snapshot,
    const integrations::fc3::CameraBasis& camera) noexcept {
  return rgf::aimbot::ChooseTarget(snapshot, ViewOf(camera),
                                   ChoiceFromSettings(), &RankAgainstSettings,
                                   integrations::fc3::FindSelf(snapshot));
}

std::uintptr_t CameraState(const integrations::fc3::EntitySnapshot& snapshot,
                           const rgf::math::Vec3& forward) noexcept {
  if (CameraStateCache() != 0 &&
      integrations::fc3::ReproducesTheView(CameraStateCache(), forward)) {
    return CameraStateCache();
  }

  const integrations::fc3::EntityInfo* const kPlayer{
      integrations::fc3::SelfEntity(snapshot)};
  if (kPlayer == nullptr) {
    return 0;
  }
  CameraStateCache() =
      integrations::fc3::FindViewAngles(kPlayer->address, forward).value_or(0);

  return CameraStateCache();
}

void UpdateReach() noexcept {
  static std::uint64_t frames{0};
  ++frames;

  const rgf::aimbot::Choice kChoice{ChoiceFromSettings()};
  if (!kChoice.WantsReach()) {
    return;
  }

  const std::expected<integrations::fc3::CameraBasis, std::error_code> kCamera{
      integrations::fc3::ReadCamera()};
  if (!kCamera) {
    return;
  }

  const integrations::fc3::EntitySnapshot& kSnapshot{
      integrations::fc3::LastSnapshot()};
  const integrations::fc3::PawnInfo* const kSelf{
      integrations::fc3::FindSelf(kSnapshot)};
  const rgf::math::Ray kView{ViewOf(*kCamera)};

  for (const integrations::fc3::EntityInfo& kEntity :
       integrations::fc3::Entities(kSnapshot)) {
    const std::optional<rgf::aimbot::Target> kCandidate{
        rgf::aimbot::CandidateOf(kEntity, kView, kChoice, &RankAgainstSettings,
                                 kSelf)};
    if (!kCandidate) {
      continue;
    }

    integrations::fc3::ObserveReach(kCandidate->entity, kCamera->position,
                                    kCandidate->point, frames);
  }
}

}  // namespace integrations::fc3::adapter
