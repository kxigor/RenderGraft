#pragma once

#include <cstddef>
#include <cstdint>

namespace rgf::integrations::fc3 {

constexpr std::int32_t kNoArmy{-1};

constexpr std::uint32_t kAgentUnknown{0};
constexpr std::uint32_t kAgentPlayer{1};
constexpr std::uint32_t kAgentCompanion{2};
constexpr std::uint32_t kAgentCivilian{3};

constexpr std::int32_t kFactionUnknown{0};
constexpr std::int32_t kFactionRebel{1};
constexpr std::int32_t kFactionPirate{2};
constexpr std::int32_t kFactionPrivateer{3};

enum class AgentKind : std::uint8_t { Pawn, Animal, SimpleAnimal, Vehicle };

constexpr std::size_t kAgentKindCount{4};

static_assert(kAgentKindCount ==
              static_cast<std::size_t>(AgentKind::Vehicle) + 1);

struct PawnInfo {
  AgentKind kind{AgentKind::Pawn};
  std::int32_t army{kNoArmy};
  std::int32_t faction{kFactionUnknown};
  std::uint32_t agentType{};
  std::uint8_t ownArmyBit{};
  std::uint8_t hostileMask{};
  std::uint8_t reverseHostileMask{};
  bool dead{};
};

}  // namespace rgf::integrations::fc3
