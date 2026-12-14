#include <integrations/fc3/aimbot/aimbot.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <optional>
#include <rgf/math/direction.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::fc3::aimbot {

rgf::math::Vec3 AimPoint(const EntityInfo& entity) noexcept {
  if (entity.head) {
    return *entity.head;
  }
  if (entity.body) {
    return *entity.body;
  }

  return entity.transform.TransformPoint(entity.box.Centre());
}

std::optional<Target> CandidateOf(const EntityInfo& entity,
                                  const rgf::math::Ray& view,
                                  const Choice& choice, RankFn rank,
                                  const PawnInfo* self) noexcept {
  const std::optional<Ranking> kRanking{rank(entity, self)};
  if (!kRanking) {
    return std::nullopt;
  }

  const rgf::math::Vec3 kPoint{AimPoint(entity)};
  const rgf::math::Vec3 kOffset{kPoint - view.origin};
  const float kDistance{kOffset.Length()};
  if (!choice.InRange(kDistance)) {
    return std::nullopt;
  }

  const rgf::math::Angle kError{
      rgf::math::AngleBetween(view.direction, kOffset)};
  if (!choice.InCone(kError)) {
    return std::nullopt;
  }

  return Target{/*entity   = */ entity.address,
                /*point    = */ kPoint,
                /*error    = */ kError,
                /*distance = */ kDistance,
                /*ranking  = */ *kRanking};
}

std::optional<Target> ChooseTarget(const EntitySnapshot& snapshot,
                                   const rgf::math::Ray& view,
                                   const Choice& choice, RankFn rank,
                                   const PawnInfo* self) noexcept {
  std::optional<Target> best;
  float bestScore{};

  for (const EntityInfo& kEntity : Entities(snapshot)) {
    const std::optional<Target> kCandidate{
        CandidateOf(kEntity, view, choice, rank, self)};
    if (!kCandidate) {
      continue;
    }

    const float kScore{choice.ScoreOf(*kCandidate)};
    if (best && bestScore >= kScore) {
      continue;
    }

    bestScore = kScore;
    best = kCandidate;
  }

  return best;
}

}  // namespace integrations::fc3::aimbot
