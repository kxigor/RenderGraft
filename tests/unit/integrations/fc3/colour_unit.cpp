#include <gtest/gtest.h>

#include <cstdint>
#include <rgf/integrations/fc3/internal/kind.hpp>
#include <rgf/integrations/fc3/internal/structs.hpp>

#include "palette.hpp"

namespace {

using rgf::integrations::fc3::Kind;

TEST(EspColourUnit, TheDeadKeepTheirOwnColourWhateverTheyWere) {
  rgf::integrations::fc3::EntityInfo entity{};
  entity.pawn = rgf::integrations::fc3::PawnInfo{.dead = true};

  const std::uint32_t kDead{rgf::esp::ColourOf(entity, Kind::Enemy)};
  entity.pawn->dead = false;

  EXPECT_NE(kDead, rgf::esp::ColourOf(entity, Kind::Enemy));
}

TEST(EspColourUnit, EveryKindHasAColour) {
  const rgf::integrations::fc3::EntityInfo kEntity{};

  for (const Kind kKind :
       {Kind::Self, Kind::Enemy, Kind::Ally, Kind::Civilian, Kind::Predator,
        Kind::Animal, Kind::Bird, Kind::Vehicle, Kind::Prop}) {
    EXPECT_NE(rgf::esp::ColourOf(kEntity, kKind), 0U);
  }
}

}  // namespace
