#include <gtest/gtest.h>

#include "component_fixture.hpp"
#include "internal/components.hpp"
#include "internal/layout.hpp"

namespace {

using Fc3ComponentUnit = rgf::test::fc3::Fc3ComponentFixture;

TEST_F(Fc3ComponentUnit, TakesTheMatrixFromTheComponentThatHoldsABasis) {
  const auto kMatrix{integrations::fc3::ReadComponentWorldMatrix(At(kEntity))};

  ASSERT_TRUE(kMatrix.has_value());
  EXPECT_FLOAT_EQ(kMatrix->Translation().x, 7.0F);
  EXPECT_FLOAT_EQ(kMatrix->Translation().y, 8.0F);
  EXPECT_FLOAT_EQ(kMatrix->Translation().z, 9.0F);
}

// The first component is scanned first and holds nothing basis-shaped, which is
// the normal case: an entity carries many components and only one answers.
TEST_F(Fc3ComponentUnit, StepsPastAComponentWhoseSlotIsNotABasis) {
  PokeFloat(kComponentOne + integrations::fc3::kComponentWorldMatrix, 3.0F);

  const auto kMatrix{integrations::fc3::ReadComponentWorldMatrix(At(kEntity))};

  ASSERT_TRUE(kMatrix.has_value());
  EXPECT_FLOAT_EQ(kMatrix->Translation().x, 7.0F);
}

TEST_F(Fc3ComponentUnit, StepsOverAnEmptySlot) {
  Poke(kComponentArray, 0);

  const auto kMatrix{integrations::fc3::ReadComponentWorldMatrix(At(kEntity))};

  ASSERT_TRUE(kMatrix.has_value());
  EXPECT_FLOAT_EQ(kMatrix->Translation().x, 7.0F);
}

TEST_F(Fc3ComponentUnit, FindsNothingWhenNoComponentHoldsABasis) {
  PokeRigidMatrix(kComponentTwo + integrations::fc3::kComponentWorldMatrix,
                  0.0F, 0.0F, 0.0F);
  PokeFloat(kComponentTwo + integrations::fc3::kComponentWorldMatrix, 5.0F);

  EXPECT_FALSE(
      integrations::fc3::ReadComponentWorldMatrix(At(kEntity)).has_value());
}

TEST_F(Fc3ComponentUnit, RefusesAnImplausibleComponentCount) {
  Poke(kEntity + integrations::fc3::kEntityComponentCount, 100000);

  EXPECT_FALSE(
      integrations::fc3::ReadComponentWorldMatrix(At(kEntity)).has_value());
}

}  // namespace
