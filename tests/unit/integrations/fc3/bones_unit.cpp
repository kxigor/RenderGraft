#include <gtest/gtest.h>

#include <cstdint>

#include "component_fixture.hpp"
#include "internal/bones.hpp"
#include "internal/layout.hpp"

namespace {

using rgf::testing::Fc3ComponentFixture;

// The skeleton's pose rides in the same component that holds the world matrix,
// and a bone is named only by a hash: the retail build keeps no bone name
// strings at all. "Head" hashes to kHeadBoneKey under the engine's own CRC-32.
class Fc3BoneUnit : public Fc3ComponentFixture {
 protected:
  static constexpr std::uint32_t kBoneArray{0x2800};
  static constexpr std::uint32_t kBones{3};
  static constexpr std::uint32_t kHeadSlot{2};

  void SetUp() override {
    Fc3ComponentFixture::SetUp();
    if (page_ == nullptr) {
      return;
    }

    Poke(kComponentTwo + rgf::integrations::fc3::kComponentBoneArray,
         At(kBoneArray));
    Poke(kComponentTwo + rgf::integrations::fc3::kComponentBoneCount, kBones);

    PokeBone(0, 0x11111111, 0.0F, 0.0F, 0.0F);
    PokeBone(1, 0x22222222, 0.0F, 0.0F, 0.9F);
    PokeBone(kHeadSlot, rgf::integrations::fc3::kHeadBoneKey, 0.02F, 0.0F,
             1.5F);
  }

  void PokeBone(std::uint32_t slot, std::uint32_t key, float x, float y,
                float z) {
    const std::uintptr_t kEntry{kBoneArray +
                                (slot * rgf::integrations::fc3::kBoneStride)};
    Poke(kEntry, key);
    PokeFloat(kEntry + rgf::integrations::fc3::kBonePosePosition, x);
    PokeFloat(kEntry + rgf::integrations::fc3::kBonePosePosition + 4, y);
    PokeFloat(kEntry + rgf::integrations::fc3::kBonePosePosition + 8, z);
  }
};

TEST_F(Fc3BoneUnit, PlacesTheHeadBoneInTheWorld) {
  const auto kHead{rgf::integrations::fc3::ReadBonePoints(At(kEntity)).head};

  ASSERT_TRUE(kHead.has_value());
  EXPECT_FLOAT_EQ(kHead->x, 7.02F);
  EXPECT_FLOAT_EQ(kHead->y, 8.0F);
  EXPECT_FLOAT_EQ(kHead->z, 10.5F);
}

// Vehicles carry a skeleton and no head in it, so a miss is the ordinary answer
// rather than a failure.
TEST_F(Fc3BoneUnit, FindsNothingWhenTheSkeletonHasNoHead) {
  PokeBone(kHeadSlot, 0x33333333, 0.0F, 0.0F, 1.5F);

  EXPECT_FALSE(
      rgf::integrations::fc3::ReadBonePoints(At(kEntity)).head.has_value());
}

// A head that lands a world away came from a matrix belonging to something
// else. One stale component already put an entity 118 m from itself.
TEST_F(Fc3BoneUnit, RefusesAHeadTooFarFromItsOwnBody) {
  PokeBone(kHeadSlot, rgf::integrations::fc3::kHeadBoneKey, 0.0F, 0.0F, 40.0F);

  EXPECT_FALSE(
      rgf::integrations::fc3::ReadBonePoints(At(kEntity)).head.has_value());
}

// The spine comes out of the same walk as the head, and an animal is read for
// it alone: nothing else on one is both reliably present and inside the body.
TEST_F(Fc3BoneUnit, PlacesTheSpineBoneInTheWorld) {
  PokeBone(1, rgf::integrations::fc3::kSpineBoneKey, 0.0F, 0.0F, 0.75F);

  const auto kBones{rgf::integrations::fc3::ReadBonePoints(At(kEntity))};

  ASSERT_TRUE(kBones.body.has_value());
  EXPECT_FLOAT_EQ(kBones.body->z, 9.75F);
  EXPECT_TRUE(kBones.head.has_value());
}

// An animal has a spine and no head bone under that name, and must still come
// back with the half that exists rather than with nothing at all.
TEST_F(Fc3BoneUnit, KeepsTheSpineWhenThereIsNoHead) {
  PokeBone(1, rgf::integrations::fc3::kSpineBoneKey, 0.0F, 0.0F, 0.75F);
  PokeBone(kHeadSlot, 0x33333333, 0.0F, 0.0F, 1.5F);

  const auto kBones{rgf::integrations::fc3::ReadBonePoints(At(kEntity))};

  EXPECT_FALSE(kBones.head.has_value());
  ASSERT_TRUE(kBones.body.has_value());
  EXPECT_FLOAT_EQ(kBones.body->z, 9.75F);
}

TEST_F(Fc3BoneUnit, RefusesAnImplausibleBoneCount) {
  Poke(kComponentTwo + rgf::integrations::fc3::kComponentBoneCount, 100000);

  EXPECT_FALSE(
      rgf::integrations::fc3::ReadBonePoints(At(kEntity)).head.has_value());
}

}  // namespace
