#include <gtest/gtest.h>

#include <cstddef>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>

namespace {

constexpr float kUnitTolerance{0.05F};
constexpr float kAxisTolerance{0.05F};
constexpr float kProductTolerance{0.01F};

[[nodiscard]] constexpr rgf::math::Matrix4 TranslationMatrix(
    const rgf::math::Vec3& translation) {
  return rgf::math::Matrix4{.cells = {1.0F, 0.0F, 0.0F, 0.0F,  //
                                      0.0F, 1.0F, 0.0F, 0.0F,  //
                                      0.0F, 0.0F, 1.0F, 0.0F,  //
                                      translation.x, translation.y,
                                      translation.z, 1.0F}};
}

constexpr auto kIdentity{TranslationMatrix({})};

}  // namespace

TEST(Matrix4Unit, RowReadsTheFirstThreeCellsOfThatRow) {
  constexpr auto kMatrix{TranslationMatrix({.x = 7.0F, .y = 8.0F, .z = 9.0F})};

  const rgf::math::Vec3 kRow{kMatrix.Row(3)};

  EXPECT_FLOAT_EQ(kRow.x, 7.0F);
  EXPECT_FLOAT_EQ(kRow.y, 8.0F);
  EXPECT_FLOAT_EQ(kRow.z, 9.0F);
}

TEST(Matrix4Unit, TranslationIsTheLastRow) {
  constexpr auto kMatrix{TranslationMatrix({.x = -4.0F, .z = 2.5F})};

  const rgf::math::Vec3 kTranslation{kMatrix.Translation()};

  EXPECT_FLOAT_EQ(kTranslation.x, -4.0F);
  EXPECT_FLOAT_EQ(kTranslation.y, 0.0F);
  EXPECT_FLOAT_EQ(kTranslation.z, 2.5F);
}

TEST(Matrix4Unit, IsRigidAcceptsTheIdentity) {
  EXPECT_TRUE(kIdentity.IsRigid(kUnitTolerance, kAxisTolerance));
}

// A component's bytes at the same offsets are not a transform, and that is what
// this distinguishes.
TEST(Matrix4Unit, IsRigidRejectsAScaledBasis) {
  rgf::math::Matrix4 matrix{kIdentity};
  constexpr float kScale{2.0F};
  matrix.cells.at(0) = kScale;

  EXPECT_FALSE(matrix.IsRigid(kUnitTolerance, kAxisTolerance));
}

TEST(Matrix4Unit, IsRigidRejectsANonPerpendicularBasis) {
  rgf::math::Matrix4 matrix{kIdentity};
  constexpr std::size_t kSecondRow{rgf::math::kOrder};
  matrix.cells.at(kSecondRow) = 1.0F;
  matrix.cells.at(kSecondRow + 1) = 0.0F;

  EXPECT_FALSE(matrix.IsRigid(kUnitTolerance, kAxisTolerance));
}

TEST(Matrix4Unit, TransformPointOnTheIdentityIsTheTranslation) {
  constexpr auto kMatrix{
      TranslationMatrix({.x = 10.0F, .y = 20.0F, .z = 30.0F})};

  const rgf::math::Vec3 kWorld{
      kMatrix.TransformPoint(rgf::math::Vec3{.x = 1.0F, .y = 2.0F, .z = 3.0F})};

  EXPECT_FLOAT_EQ(kWorld.x, 11.0F);
  EXPECT_FLOAT_EQ(kWorld.y, 22.0F);
  EXPECT_FLOAT_EQ(kWorld.z, 33.0F);
}

// A quarter turn about Z sends +x to +y, which pins the row order.
TEST(Matrix4Unit, TransformPointAppliesTheRowsAsAxes) {
  constexpr rgf::math::Matrix4 kMatrix{
      .cells = {0.0F, 1.0F, 0.0F, 0.0F, -1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F,
                1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}};

  const rgf::math::Vec3 kWorld{
      kMatrix.TransformPoint(rgf::math::Vec3{.x = 1.0F, .y = 0.0F, .z = 0.0F})};

  EXPECT_FLOAT_EQ(kWorld.x, 0.0F);
  EXPECT_FLOAT_EQ(kWorld.y, 1.0F);
  EXPECT_FLOAT_EQ(kWorld.z, 0.0F);
}

TEST(Matrix4Unit, MultiplyByTheIdentityReturnsTheOperand) {
  constexpr auto kMatrix{TranslationMatrix({.x = 5.0F})};

  const rgf::math::Matrix4 kProduct{rgf::math::Multiply(kMatrix, kIdentity)};

  for (std::size_t cell{0}; cell < rgf::math::kCellCount; ++cell) {
    EXPECT_FLOAT_EQ(kProduct.cells.at(cell), kMatrix.cells.at(cell));
  }
}

TEST(MathProjectionUnit, MultiplyMatchesAHandComputedProduct) {
  const rgf::math::Matrix4 kLhs{.cells = {1.0F, 2.0F, 0.0F, 0.0F,  //
                                          0.0F, 1.0F, 0.0F, 0.0F,  //
                                          0.0F, 0.0F, 1.0F, 0.0F,  //
                                          3.0F, 0.0F, 0.0F, 1.0F}};
  const rgf::math::Matrix4 kRhs{.cells = {2.0F, 0.0F, 0.0F, 0.0F,  //
                                          0.0F, 2.0F, 0.0F, 0.0F,  //
                                          0.0F, 0.0F, 2.0F, 0.0F,  //
                                          0.0F, 5.0F, 0.0F, 1.0F}};

  const rgf::math::Matrix4 kProduct{rgf::math::Multiply(kLhs, kRhs)};

  EXPECT_NEAR(kProduct.cells.at(0), 2.0F, kProductTolerance);
  EXPECT_NEAR(kProduct.cells.at(1), 4.0F, kProductTolerance);
  EXPECT_NEAR(kProduct.cells.at(5), 2.0F, kProductTolerance);
  EXPECT_NEAR(kProduct.cells.at(12), 6.0F, kProductTolerance);
  EXPECT_NEAR(kProduct.cells.at(13), 5.0F, kProductTolerance);
  EXPECT_NEAR(kProduct.cells.at(15), 1.0F, kProductTolerance);
}
