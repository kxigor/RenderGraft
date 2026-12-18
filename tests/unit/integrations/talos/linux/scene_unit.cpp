#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <integrations/talos/linux/layout.hpp>
#include <rgf/core/cast.hpp>

#include "linux/scene.hpp"

namespace {

namespace native = integrations::talos::linux_profile;

using rgf::math::Aabb;
using rgf::math::Vec3;

constexpr Vec3 kPosition{.x = 2.0F, .y = 4.0F, .z = 6.0F};
constexpr Aabb kBounds{.min = {.x = -1.0F, .y = -2.0F, .z = -3.0F},
                       .max = {.x = 1.0F, .y = 2.0F, .z = 3.0F}};

struct Renderable {
  std::uintptr_t table{};
  Aabb bounds{kBounds};
};

struct Entity {
  std::uintptr_t table{};
  Vec3 position{kPosition};
  const Renderable* renderable{};
};

native::Placement* Placement(native::Placement* output,
                             const native::Entity* entity) {
  output->position = rgf::core::PointerCast<const Entity*>(entity)->position;
  return output;
}

const native::Renderable* GetRenderable(const native::Entity* entity) {
  return rgf::core::PointerCast<const native::Renderable*>(
      rgf::core::PointerCast<const Entity*>(entity)->renderable);
}

Aabb* WorldBounds(Aabb* output, const native::Renderable* renderable) {
  *output = rgf::core::PointerCast<const Renderable*>(renderable)->bounds;
  return output;
}

struct LinuxSceneAbi : testing::Test {
  LinuxSceneAbi() {
    entityTable.at(native::kPlacementSlot) =
        std::bit_cast<std::uintptr_t>(&Placement);
    entityTable.at(native::kRenderableSlot) =
        std::bit_cast<std::uintptr_t>(&GetRenderable);
    renderableTable.at(native::kWorldBoundsSlot) =
        std::bit_cast<std::uintptr_t>(&WorldBounds);
    renderable.table = std::bit_cast<std::uintptr_t>(renderableTable.data());
    entity.table = std::bit_cast<std::uintptr_t>(entityTable.data());
    entity.renderable = &renderable;
  }

  std::array<std::uintptr_t, native::kRenderableSlot + 1> entityTable{};
  std::array<std::uintptr_t, native::kWorldBoundsSlot + 1> renderableTable{};
  Renderable renderable;
  Entity entity;
};

TEST_F(LinuxSceneAbi, PassesPlacementOutputBeforeTheEntity) {
  const auto kPositionResult{native::GetSceneProfile().position(
      std::bit_cast<std::uintptr_t>(&entity))};
  ASSERT_TRUE(kPositionResult.has_value());
  EXPECT_FLOAT_EQ(kPositionResult->x, kPosition.x);
  EXPECT_FLOAT_EQ(kPositionResult->y, kPosition.y);
  EXPECT_FLOAT_EQ(kPositionResult->z, kPosition.z);
}

TEST_F(LinuxSceneAbi, PassesBoundsOutputBeforeTheRenderable) {
  const auto kBoundsResult{
      native::GetSceneProfile().bounds(std::bit_cast<std::uintptr_t>(&entity))};
  ASSERT_TRUE(kBoundsResult.has_value());
  const auto& kValue{*kBoundsResult};
  if (!kValue) {
    FAIL() << "Renderable bounds are missing";
  }
  EXPECT_FLOAT_EQ(kValue->min.x, kBounds.min.x);
  EXPECT_FLOAT_EQ(kValue->max.z, kBounds.max.z);
  entity.renderable = nullptr;
  const auto kMissing{
      native::GetSceneProfile().bounds(std::bit_cast<std::uintptr_t>(&entity))};
  ASSERT_TRUE(kMissing.has_value());
  EXPECT_FALSE(kMissing->has_value());
}

}  // namespace
