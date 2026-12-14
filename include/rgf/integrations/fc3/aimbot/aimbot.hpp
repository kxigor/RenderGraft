#pragma once

#include <cstdint>
#include <optional>
#include <rgf/integrations/fc3/snapshot.hpp>
#include <rgf/math/angle.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/math/scale.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::aimbot {

struct Ranking {
  constexpr Ranking(float priority, float reach) noexcept
      : priority{priority}, reach{reach} {}

  float priority;
  float reach;
};

struct Target {
  Target(std::uintptr_t entity, const math::Vec3& point, math::Angle error,
         float distance, const Ranking& ranking) noexcept
      : entity{entity},
        point{point},
        error{error},
        distance{distance},
        ranking{ranking} {}

  std::uintptr_t entity;
  math::Vec3 point;
  math::Angle error;
  float distance;
  Ranking ranking;
};

using RankFn = std::optional<Ranking> (*)(
    const integrations::fc3::EntityInfo& entity,
    const integrations::fc3::PawnInfo* self) noexcept;

class Limits {
 public:
  constexpr Limits(float maxDistance, math::Angle maxError) noexcept
      : maxDistance_{maxDistance}, maxError_{maxError} {}

  [[nodiscard]] constexpr bool InRange(float distance) const noexcept {
    return distance <= maxDistance_;
  }

  [[nodiscard]] constexpr bool InCone(math::Angle error) const noexcept {
    return error <= maxError_;
  }

  [[nodiscard]] constexpr float NearError(math::Angle error) const noexcept {
    return math::Nearness(error.radians, maxError_.radians);
  }

  [[nodiscard]] constexpr float NearRange(float distance) const noexcept {
    return math::Nearness(distance, maxDistance_);
  }

 private:
  float maxDistance_;
  math::Angle maxError_;
};

class Weights {
 public:
  constexpr Weights(float aim, float distance, float priority,
                    float reach) noexcept
      : aim_{aim}, distance_{distance}, priority_{priority}, reach_{reach} {}

  [[nodiscard]] constexpr bool WantsReach() const noexcept {
    return reach_ > 0.0F;
  }

  [[nodiscard]] constexpr float Applied(const Limits& limits,
                                        const Target& target) const noexcept {
    const Ranking& kRanking{target.ranking};

    // clang-format off
    return (aim_      * limits.NearError(target.error))
         + (distance_ * limits.NearRange(target.distance))
         + (priority_ * kRanking.priority)
         + (reach_    * kRanking.reach);
    // clang-format on
  }

 private:
  float aim_;
  float distance_;
  float priority_;
  float reach_;
};

class Choice {
 public:
  constexpr Choice(const Limits& limits, const Weights& weights) noexcept
      : limits_{limits}, weights_{weights} {}

  [[nodiscard]] constexpr bool InRange(float distance) const noexcept {
    return limits_.InRange(distance);
  }

  [[nodiscard]] constexpr bool InCone(math::Angle error) const noexcept {
    return limits_.InCone(error);
  }

  [[nodiscard]] constexpr bool WantsReach() const noexcept {
    return weights_.WantsReach();
  }

  [[nodiscard]] constexpr float ScoreOf(const Target& target) const noexcept {
    return weights_.Applied(limits_, target);
  }

 private:
  Limits limits_;
  Weights weights_;
};

[[nodiscard]] math::Vec3 AimPoint(
    const integrations::fc3::EntityInfo& entity) noexcept;

[[nodiscard]] std::optional<Target> CandidateOf(
    const integrations::fc3::EntityInfo& entity, const math::Ray& view,
    const Choice& choice, RankFn rank,
    const integrations::fc3::PawnInfo* self) noexcept;

[[nodiscard]] std::optional<Target> ChooseTarget(
    const integrations::fc3::EntitySnapshot& snapshot, const math::Ray& view,
    const Choice& choice, RankFn rank,
    const integrations::fc3::PawnInfo* self) noexcept;

}  // namespace rgf::aimbot
