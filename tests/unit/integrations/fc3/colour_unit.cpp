#include <gtest/gtest.h>

#include <cstdint>
#include <integrations/fc3/entity_info.hpp>

#include "esp/palette.hpp"
#include "internal/kind.hpp"

namespace {

using integrations::fc3::Kind;

TEST(EspColourUnit, TheDeadKeepTheirOwnColourWhateverTheyWere) {
  integrations::fc3::EntityInfo entity{};
  entity.pawn = integrations::fc3::PawnInfo{.dead = true};

  const std::uint32_t kDead{
      integrations::fc3::esp::ColourOf(entity, Kind::Enemy)};
  entity.pawn->dead = false;

  EXPECT_NE(kDead, integrations::fc3::esp::ColourOf(entity, Kind::Enemy));
}

TEST(EspColourUnit, EveryKindHasAColour) {
  const integrations::fc3::EntityInfo kEntity{};

  for (const Kind kKind :
       {Kind::Self, Kind::Enemy, Kind::Ally, Kind::Civilian, Kind::Predator,
        Kind::Animal, Kind::Bird, Kind::Vehicle, Kind::Prop}) {
    EXPECT_NE(integrations::fc3::esp::ColourOf(kEntity, kKind), 0U);
  }
}

}  // namespace
