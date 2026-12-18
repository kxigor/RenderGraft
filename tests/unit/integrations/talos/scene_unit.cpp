#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <integrations/talos/internal/camera.hpp>
#include <integrations/talos/scene.hpp>
#include <string_view>

namespace {

using integrations::talos::ObjectKind;
using integrations::talos::Scene;
using integrations::talos::SceneFrame;
using integrations::talos::SceneProfile;
using integrations::talos::internal::Camera;
using rgf::math::Aabb;
using rgf::math::Vec3;

constexpr rgf::render::SurfaceSize kSurface{.width = 1280, .height = 720};
constexpr Aabb kBounds{.min = {.x = -1.0F, .y = -1.0F, .z = -6.0F},
                       .max = {.x = 1.0F, .y = 1.0F, .z = -4.0F}};
constexpr std::int32_t kEntityCount{3};
constexpr std::size_t kClassNameBytes{96};
constexpr Camera kCamera{
    .projection = {.cells = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                             0.0F, 0.0F, -1.0F, -0.1F, 0.0F, 0.0F, -1.0F,
                             0.0F}},
    .view = {1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0}};

template <typename T>
[[nodiscard]] std::uintptr_t Address(T* pointer) noexcept {
  return std::bit_cast<std::uintptr_t>(pointer);
}

struct ArrayHeader {
  std::uintptr_t data{};
  std::int32_t count{};
  std::int32_t capacity{};
};

struct HandleEntry {
  std::uint16_t generation{};
  std::uint16_t flags{};
  std::uint32_t reserved{};
  std::uintptr_t object{};
  std::int32_t next{};
  std::uint32_t padding{};
};

struct ClassInfo {
  std::uintptr_t name{};
};

struct Entity {
  std::uintptr_t table{};
  std::uintptr_t world{};
  ClassInfo type;
  Vec3 position;
  std::optional<Aabb> bounds{kBounds};
};

struct World {
  ArrayHeader entities;
  std::uintptr_t network{1};
};

struct Region {
  std::int32_t left{};
  std::int32_t top{};
  std::int32_t right{static_cast<std::int32_t>(kSurface.width)};
  std::int32_t bottom{static_cast<std::int32_t>(kSurface.height)};
};

struct Renderer {
  Camera camera{kCamera};
  std::uintptr_t region{};
};

[[nodiscard]] std::uintptr_t Class(const void* entity) {
  return Address(&static_cast<const Entity*>(entity)->type);
}

[[nodiscard]] std::expected<Vec3, std::error_code> Position(
    std::uintptr_t entity) noexcept {
  return std::bit_cast<const Entity*>(entity)->position;
}

[[nodiscard]] std::expected<std::optional<Aabb>, std::error_code> Bounds(
    std::uintptr_t entity) noexcept {
  return std::bit_cast<const Entity*>(entity)->bounds;
}

struct SceneFixture : testing::Test {
  SceneFixture() {
    constexpr std::string_view kJammerName{"CJammerItemEntity"};
    std::ranges::copy(kJammerName, name.begin());
    unknown.table = Address(objectTable.data());
    unknown.type.name = Address(unknownName.data());
    jammer.table = Address(objectTable.data());
    jammer.type.name = Address(name.data());
    player.table = Address(playerTable.data());
    player.world = Address(&world);
    entities = {Address(&jammer), Address(&unknown), 0};
    world.entities = {.data = Address(entities.data()),
                      .count = kEntityCount,
                      .capacity = kEntityCount};
    handles.at(0).object = Address(&unknown);
    handles.at(1).object = Address(&player);
    registry = {.data = Address(handles.data()), .count = 2, .capacity = 2};
    renderer.region = Address(&region);
    profile = {.handleRegistryRva = Address(&registry),
               .playerTableRva = Address(playerTable.data()),
               .entityWorldOffset = offsetof(Entity, world),
               .worldEntitiesOffset = offsetof(World, entities),
               .worldNetworkOffset = offsetof(World, network),
               .classNameOffset = offsetof(ClassInfo, name),
               .rendererCameraOffset = offsetof(Renderer, camera),
               .rendererRegionOffset = offsetof(Renderer, region),
               .regionRectanglesOffset = 0,
               .position = &Position,
               .bounds = &Bounds};
  }

  [[nodiscard]] std::expected<std::optional<SceneFrame>, std::error_code>
  Capture(Scene& scene) {
    return scene.Capture(Address(&renderer), kSurface);
  }

  std::array<std::uintptr_t, 1> playerTable{Address(&Class)};
  std::array<std::uintptr_t, 1> objectTable{Address(&Class)};
  std::array<char, kClassNameBytes> name{};
  std::array<char, kClassNameBytes> unknownName{};
  Entity player;
  Entity jammer;
  Entity unknown;
  std::array<std::uintptr_t, kEntityCount> entities{};
  World world;
  std::array<HandleEntry, 2> handles{};
  ArrayHeader registry;
  Region region;
  Renderer renderer;
  SceneProfile profile;
};

TEST_F(SceneFixture, CollectsRecognizedObjectsAndSkipsUnknownAndEmptyEntries) {
  Scene scene{0, profile};
  const auto kFrame{Capture(scene)};
  ASSERT_TRUE(kFrame.has_value());
  const auto& kSnapshot{*kFrame};
  if (!kSnapshot) {
    FAIL() << "Scene snapshot was rejected";
  }
  ASSERT_EQ(kSnapshot->objects.size(), 1U);
  const auto& kObject{kSnapshot->objects.front()};
  EXPECT_EQ(kObject.kind, ObjectKind::Jammer);
  EXPECT_FLOAT_EQ(kObject.bounds.min.z, kBounds.min.z);
  EXPECT_FLOAT_EQ(kObject.bounds.max.x, kBounds.max.x);
  EXPECT_EQ(kSnapshot->world, Address(&world));
}

TEST_F(SceneFixture, AcceptsScaledPrimaryRegionsOnlyWhenEnabled) {
  Scene scene{0, profile};
  region.right /= 2;
  region.bottom /= 2;
  EXPECT_EQ(Capture(scene), std::nullopt);
  profile.scaledRegions = true;
  const auto kFrame{Capture(scene)};
  ASSERT_TRUE(kFrame.has_value());
  EXPECT_TRUE(kFrame->has_value());
  region.bottom /= 2;
  EXPECT_EQ(Capture(scene), std::nullopt);
  constexpr std::int32_t kSmallSquare{16};
  region.right = kSmallSquare;
  region.bottom = kSmallSquare;
  EXPECT_EQ(Capture(scene), std::nullopt);
}

TEST_F(SceneFixture, IgnoresUiAndDistantCameras) {
  Scene scene{0, profile};
  renderer.camera = Camera{};
  EXPECT_EQ(Capture(scene), std::nullopt);
  renderer.camera = kCamera;
  constexpr double kDistantOrigin{100.0};
  constexpr std::size_t kTranslationX{3};
  renderer.camera.view.at(kTranslationX) = -kDistantOrigin;
  EXPECT_EQ(Capture(scene), std::nullopt);
}

TEST_F(SceneFixture, RejectsForegroundClipRangeWithoutRejectingWorldZoom) {
  Scene scene{0, profile};
  constexpr std::size_t kDepthCell{10};
  constexpr std::size_t kNearCell{11};
  constexpr float kForegroundDepth{-1.002002F};
  constexpr float kForegroundNear{-0.2002002F};
  constexpr float kWorldDepth{-1.000001F};
  constexpr float kWorldNear{-0.2000001F};
  constexpr float kMinimumWorldFarPlane{1000.0F};
  constexpr float kZoom{2.0F};
  renderer.camera.projection.cells.at(kDepthCell) = kForegroundDepth;
  renderer.camera.projection.cells.at(kNearCell) = kForegroundNear;
  EXPECT_TRUE(Capture(scene).value().has_value());
  profile.minimumFarPlane = kMinimumWorldFarPlane;
  EXPECT_EQ(Capture(scene), std::nullopt);
  renderer.camera.projection.cells.at(kDepthCell) = kWorldDepth;
  renderer.camera.projection.cells.at(kNearCell) = kWorldNear;
  renderer.camera.projection.cells.front() *= kZoom;
  const auto kFrame{Capture(scene)};
  ASSERT_TRUE(kFrame.has_value());
  const auto& kSnapshot{*kFrame};
  if (!kSnapshot) {
    FAIL() << "World camera was rejected";
  }
  EXPECT_FLOAT_EQ(kSnapshot->projection.Cell(0, 0), kZoom);
}

TEST_F(SceneFixture, FindsPlayerAgainAfterRegistryReorderingAndWorldLoss) {
  Scene scene{0, profile};
  ASSERT_TRUE(Capture(scene).value().has_value());
  std::swap(handles.front(), handles.back());
  const auto kReordered{Capture(scene)};
  ASSERT_TRUE(kReordered.has_value());
  const auto& kReorderedSnapshot{*kReordered};
  if (!kReorderedSnapshot) {
    FAIL() << "Scene snapshot was rejected";
  }
  EXPECT_EQ(kReorderedSnapshot->objects.size(), 1U);
  world.network = 0;
  const auto kGone{Capture(scene)};
  ASSERT_TRUE(kGone.has_value());
  const auto& kGoneSnapshot{*kGone};
  if (!kGoneSnapshot) {
    FAIL() << "Scene snapshot was rejected";
  }
  EXPECT_TRUE(kGoneSnapshot->objects.empty());
}

TEST_F(SceneFixture, RejectsInvalidArrayCountsBeforeWalkingMemory) {
  Scene scene{0, profile};
  registry.count = registry.capacity + 1;
  const auto kRegistry{Capture(scene)};
  ASSERT_FALSE(kRegistry.has_value());
  EXPECT_EQ(kRegistry.error(), std::errc::value_too_large);
  registry.count = registry.capacity;
  world.entities.count = -1;
  const auto kEntities{Capture(scene)};
  ASSERT_FALSE(kEntities.has_value());
  EXPECT_EQ(kEntities.error(), std::errc::value_too_large);
}

TEST_F(SceneFixture, OmitsMissingAndInvalidBounds) {
  Scene scene{0, profile};
  jammer.bounds.reset();
  const auto kMissing{Capture(scene)};
  ASSERT_TRUE(kMissing.has_value());
  const auto& kMissingSnapshot{*kMissing};
  if (!kMissingSnapshot) {
    FAIL() << "Scene snapshot was rejected";
  }
  EXPECT_TRUE(kMissingSnapshot->objects.empty());
  jammer.bounds = kBounds;
  jammer.bounds->max.x = jammer.bounds->min.x - 1.0F;
  const auto kInvalid{Capture(scene)};
  ASSERT_TRUE(kInvalid.has_value());
  const auto& kInvalidSnapshot{*kInvalid};
  if (!kInvalidSnapshot) {
    FAIL() << "Scene snapshot was rejected";
  }
  EXPECT_TRUE(kInvalidSnapshot->objects.empty());
}

}  // namespace
