#include <gtest/gtest.h>

#include <cstdint>
#include <rgf/integrations/fc3/census.hpp>
#include <rgf/integrations/fc3/internal/limits.hpp>
#include <rgf/integrations/fc3/snapshot.hpp>
#include <tuple>

#include "fc3_world.hpp"

namespace {

using rgf::testing::Fc3World;

class Fc3CensusUnit : public Fc3World {};

TEST_F(Fc3CensusUnit, CountsGroupsAndTheirEntities) {
  const rgf::integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::testing::kScheduler))};

  EXPECT_EQ(kCensus.groups, 2U);
  EXPECT_EQ(kCensus.entities,
            rgf::testing::kEntitiesOne + rgf::testing::kEntitiesTwo);
  EXPECT_EQ(kCensus.skipped, 0U);
}

TEST_F(Fc3CensusUnit, EveryFrameIsCounted) {
  const std::uint32_t kBefore{rgf::integrations::fc3::LastCensus().frames};

  rgf::integrations::fc3::PublishCensus();
  rgf::integrations::fc3::PublishCensus();

  EXPECT_EQ(rgf::integrations::fc3::LastCensus().frames, kBefore + 2);
}

// One pass is not a whole world -- the engine walks it across several -- so a
// generation must add them up. Publishing each pass on its own is what made the
// overlay flicker.
TEST_F(Fc3CensusUnit, SeveralPassesInOneFrameAccumulate) {
  rgf::integrations::fc3::TakeCensus(At(rgf::testing::kScheduler));
  rgf::integrations::fc3::TakeCensus(At(rgf::testing::kScheduler));
  Settle(At(rgf::testing::kScheduler));

  const rgf::integrations::fc3::EntityCensus kCensus{
      rgf::integrations::fc3::LastCensus()};

  EXPECT_EQ(kCensus.calls, 2U);
  EXPECT_EQ(kCensus.groups, 4U);
  EXPECT_EQ(kCensus.entities,
            2 * (rgf::testing::kEntitiesOne + rgf::testing::kEntitiesTwo));
}

// A frame the engine did not walk keeps the last complete world rather than
// blanking: the reader owns its buffer until a new generation is ready.
TEST_F(Fc3CensusUnit, AFrameWithoutAWalkKeepsTheLastWorld) {
  std::ignore = Walk(At(rgf::testing::kScheduler));

  rgf::integrations::fc3::PublishCensus();

  const rgf::integrations::fc3::EntityCensus kCensus{
      rgf::integrations::fc3::LastCensus()};

  EXPECT_EQ(kCensus.entities,
            rgf::testing::kEntitiesOne + rgf::testing::kEntitiesTwo);
}

TEST_F(Fc3CensusUnit, AnUnreadableSchedulerCountsNothing) {
  const rgf::integrations::fc3::EntityCensus kCensus{Walk(0)};

  EXPECT_EQ(kCensus.groups, 0U);
  EXPECT_EQ(kCensus.entities, 0U);
}

TEST_F(Fc3CensusUnit, AGroupWithoutAnEntityGroupIsSkipped) {
  Poke(rgf::testing::kGroupTwo + rgf::integrations::fc3::kGroupEntityGroup, 0);

  const rgf::integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::testing::kScheduler))};

  EXPECT_EQ(kCensus.groups, 1U);
  EXPECT_EQ(kCensus.entities, rgf::testing::kEntitiesOne);
}

TEST_F(Fc3CensusUnit, AnEmptyGroupIsSkipped) {
  Poke(
      rgf::testing::kEntityGroupTwo + rgf::integrations::fc3::kEntityGroupCount,
      0);

  const rgf::integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::testing::kScheduler))};

  EXPECT_EQ(kCensus.groups, 1U);
  EXPECT_EQ(kCensus.entities, rgf::testing::kEntitiesOne);
}

// Capped rather than refused: a scheduler with a wrong count still holds real
// groups at the front of its array.
TEST_F(Fc3CensusUnit, AnImplausibleGroupCountIsCapped) {
  constexpr std::uint32_t kAbsurd{100000};
  Poke(rgf::testing::kScheduler + rgf::integrations::fc3::kSchedulerGroupCount,
       kAbsurd);

  const rgf::integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::testing::kScheduler))};

  EXPECT_EQ(kCensus.skipped, kAbsurd - rgf::integrations::fc3::kMaxGroups);
}

}  // namespace
