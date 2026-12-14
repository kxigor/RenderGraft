#pragma once

#include <cstdint>
#include <integrations/fc3/snapshot.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/math/ray.hpp>
#include <rgf/math/scale.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::fc3::aimbot {

struct Ranking {
  constexpr Ranking(float priority, float reach) noexcept
      : priority{priority}, reach{reach} {}

  float priority;
  float reach;
};

struct Target {
  Target(std::uintptr_t entity, const rgf::math::Vec3& point,
         rgf::math::Angle error, float distance,
         const Ranking& ranking) noexcept
      : entity{entity},
        point{point},
        error{error},
        distance{distance},
        ranking{ranking} {}

  std::uintptr_t entity;
  rgf::math::Vec3 point;
  rgf::math::Angle error;
  float distance;
  Ranking ranking;
};

using RankFn = std::optional<Ranking> (*)(const EntityInfo& entity,
                                          const PawnInfo* self) noexcept;

class Limits {
 public:
  constexpr Limits(float maxDistance, rgf::math::Angle maxError) noexcept
      : maxDistance_{maxDistance}, maxError_{maxError} {}

  [[nodiscard]] constexpr bool InRange(float distance) const noexcept {
    return distance <= maxDistance_;
  }

  [[nodiscard]] constexpr bool InCone(rgf::math::Angle error) const noexcept {
    return error <= maxError_;
  }

  [[nodiscard]] constexpr float NearError(
      rgf::math::Angle error) const noexcept {
    return rgf::math::Nearness(error.radians, maxError_.radians);
  }

  [[nodiscard]] constexpr float NearRange(float distance) const noexcept {
    return rgf::math::Nearness(distance, maxDistance_);
  }

 private:
  float maxDistance_;
  rgf::math::Angle maxError_;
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

  [[nodiscard]] constexpr bool InCone(rgf::math::Angle error) const noexcept {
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

[[nodiscard]] rgf::math::Vec3 AimPoint(const EntityInfo& entity) noexcept;

[[nodiscard]] std::optional<Target> CandidateOf(const EntityInfo& entity,
                                                const rgf::math::Ray& view,
                                                const Choice& choice,
                                                RankFn rank,
                                                const PawnInfo* self) noexcept;

[[nodiscard]] std::optional<Target> ChooseTarget(const EntitySnapshot& snapshot,
                                                 const rgf::math::Ray& view,
                                                 const Choice& choice,
                                                 RankFn rank,
                                                 const PawnInfo* self) noexcept;

}  // namespace integrations::fc3::aimbot
