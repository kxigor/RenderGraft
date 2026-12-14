#include <gtest/gtest.h>

#include <cstdint>
#include <integrations/fc3/census.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <tuple>

#include "fc3_world.hpp"
#include "internal/limits.hpp"

namespace {

using rgf::test::fc3::Fc3World;

class Fc3CensusUnit : public Fc3World {};

TEST_F(Fc3CensusUnit, CountsGroupsAndTheirEntities) {
  const integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::test::fc3::kScheduler))};

  EXPECT_EQ(kCensus.groups, 2U);
  EXPECT_EQ(kCensus.entities,
            rgf::test::fc3::kEntitiesOne + rgf::test::fc3::kEntitiesTwo);
  EXPECT_EQ(kCensus.skipped, 0U);
}

TEST_F(Fc3CensusUnit, EveryFrameIsCounted) {
  const std::uint32_t kBefore{integrations::fc3::LastCensus().frames};

  integrations::fc3::PublishCensus();
  integrations::fc3::PublishCensus();

  EXPECT_EQ(integrations::fc3::LastCensus().frames, kBefore + 2);
}

// One pass is not a whole world -- the engine walks it across several -- so a
// generation must add them up. Publishing each pass on its own is what made the
// overlay flicker.
TEST_F(Fc3CensusUnit, SeveralPassesInOneFrameAccumulate) {
  integrations::fc3::TakeCensus(At(rgf::test::fc3::kScheduler));
  integrations::fc3::TakeCensus(At(rgf::test::fc3::kScheduler));
  Settle(At(rgf::test::fc3::kScheduler));

  const integrations::fc3::EntityCensus kCensus{
      integrations::fc3::LastCensus()};

  EXPECT_EQ(kCensus.calls, 2U);
  EXPECT_EQ(kCensus.groups, 4U);
  EXPECT_EQ(kCensus.entities,
            2 * (rgf::test::fc3::kEntitiesOne + rgf::test::fc3::kEntitiesTwo));
}

// A frame the engine did not walk keeps the last complete world rather than
// blanking: the reader owns its buffer until a new generation is ready.
TEST_F(Fc3CensusUnit, AFrameWithoutAWalkKeepsTheLastWorld) {
  std::ignore = Walk(At(rgf::test::fc3::kScheduler));

  integrations::fc3::PublishCensus();

  const integrations::fc3::EntityCensus kCensus{
      integrations::fc3::LastCensus()};

  EXPECT_EQ(kCensus.entities,
            rgf::test::fc3::kEntitiesOne + rgf::test::fc3::kEntitiesTwo);
}

TEST_F(Fc3CensusUnit, AnUnreadableSchedulerCountsNothing) {
  const integrations::fc3::EntityCensus kCensus{Walk(0)};

  EXPECT_EQ(kCensus.groups, 0U);
  EXPECT_EQ(kCensus.entities, 0U);
}

TEST_F(Fc3CensusUnit, AGroupWithoutAnEntityGroupIsSkipped) {
  Poke(rgf::test::fc3::kGroupTwo + integrations::fc3::kGroupEntityGroup, 0);

  const integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::test::fc3::kScheduler))};

  EXPECT_EQ(kCensus.groups, 1U);
  EXPECT_EQ(kCensus.entities, rgf::test::fc3::kEntitiesOne);
}

TEST_F(Fc3CensusUnit, AnEmptyGroupIsSkipped) {
  Poke(rgf::test::fc3::kEntityGroupTwo + integrations::fc3::kEntityGroupCount,
       0);

  const integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::test::fc3::kScheduler))};

  EXPECT_EQ(kCensus.groups, 1U);
  EXPECT_EQ(kCensus.entities, rgf::test::fc3::kEntitiesOne);
}

// Capped rather than refused: a scheduler with a wrong count still holds real
// groups at the front of its array.
TEST_F(Fc3CensusUnit, AnImplausibleGroupCountIsCapped) {
  constexpr std::uint32_t kAbsurd{100000};
  Poke(rgf::test::fc3::kScheduler + integrations::fc3::kSchedulerGroupCount,
       kAbsurd);

  const integrations::fc3::EntityCensus kCensus{
      Walk(At(rgf::test::fc3::kScheduler))};

  EXPECT_EQ(kCensus.skipped, kAbsurd - integrations::fc3::kMaxGroups);
}

}  // namespace
