#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <integrations/talos/projection.hpp>
#include <integrations/talos/scene.hpp>
#include <rgf/process/memory.hpp>
#include <string_view>
#include <utility>

namespace integrations::talos {
namespace {

constexpr std::int32_t kMaximumEntities{65536};
constexpr std::int32_t kMaximumHandles{0x1000000};
constexpr std::size_t kClassNameBytes{96};
constexpr float kMaximumCameraDistance{32.0F};
constexpr std::size_t kRegistryEntrySize{0x18};
constexpr float kMaximumObjectSpan{256.0F};

struct PointerArray {
  std::uintptr_t data{};
  std::int32_t count{};
  std::int32_t capacity{};
};

struct RegistryEntry {
  std::uint16_t generation{};
  std::uint16_t flags{};
  std::uint32_t reserved{};
  std::uintptr_t object{};
  std::int32_t next{};
  std::uint32_t padding{};
};

struct Rectangle {
  std::int32_t left{};
  std::int32_t top{};
  std::int32_t right{};
  std::int32_t bottom{};
};

using GetClassFn = std::uintptr_t (*)(const void* entity);
static_assert(sizeof(RegistryEntry) == kRegistryEntrySize);

[[nodiscard]] bool FarPlane(const internal::Camera& camera,
                            float minimum) noexcept {
  constexpr std::size_t kDepth{2};
  constexpr std::size_t kHomogeneous{rgf::math::kOrder - 1};
  const auto& projection{camera.projection};
  const float kDifference{std::fabs(projection.Cell(kDepth, kDepth) -
                                    projection.Cell(kHomogeneous, kDepth))};
  // Keep the infinite-far limit valid without dividing by zero.
  return std::fabs(projection.Cell(kDepth, kHomogeneous)) >=
         minimum * kDifference;
}

[[nodiscard]] std::expected<bool, std::error_code> PrimaryRegion(
    rgf::render::SurfaceSize extent, std::uintptr_t renderer,
    const SceneProfile& profile) noexcept {
  const auto kRegion{rgf::process::ReadAt<std::uintptr_t>(
      renderer + profile.rendererRegionOffset)};
  if (!kRegion) {
    return std::unexpected{kRegion.error()};
  }
  if (*kRegion == 0) {
    return false;
  }
  const auto kRectangle{rgf::process::ReadAt<Rectangle>(
      *kRegion + profile.regionRectanglesOffset)};
  if (!kRectangle) {
    return std::unexpected{kRectangle.error()};
  }
  const std::int32_t kWidth{kRectangle->right - kRectangle->left};
  const std::int32_t kHeight{kRectangle->bottom - kRectangle->top};
  if (std::cmp_equal(kWidth, extent.width) &&
      std::cmp_equal(kHeight, extent.height)) {
    return true;
  }
  if (!profile.scaledRegions || kWidth <= 0 || kHeight <= 0 ||
      extent.width == 0 || extent.height == 0 ||
      std::cmp_greater(kWidth, extent.width) ||
      std::cmp_greater(kHeight, extent.height)) {
    return false;
  }
  constexpr double kScaleTolerance{0.02};
  const double kScaleX{static_cast<double>(kWidth) / extent.width};
  const double kScaleY{static_cast<double>(kHeight) / extent.height};
  return std::fabs((kScaleX / kScaleY) - 1.0) <= kScaleTolerance;
}

[[nodiscard]] std::expected<std::optional<PlayerWorld>, std::error_code>
FindPlayerWorld(std::uintptr_t player, std::uintptr_t expectedTable,
                const SceneProfile& profile) noexcept {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(player)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  if (*kTable != expectedTable) {
    return std::nullopt;
  }
  const auto kWorld{
      rgf::process::ReadAt<std::uintptr_t>(player + profile.entityWorldOffset)};
  if (!kWorld) {
    return std::unexpected{kWorld.error()};
  }
  if (*kWorld == 0) {
    return std::nullopt;
  }
  const auto kNetwork{rgf::process::ReadAt<std::uintptr_t>(
      *kWorld + profile.worldNetworkOffset)};
  if (!kNetwork) {
    return std::unexpected{kNetwork.error()};
  }
  return *kNetwork != 0
             ? std::optional{PlayerWorld{.player = player, .world = *kWorld}}
             : std::nullopt;
}

[[nodiscard]] std::expected<std::optional<PlayerWorld>, std::error_code>
EntryWorld(const PointerArray& registry, std::uint32_t index,
           std::uintptr_t expectedTable, const SceneProfile& profile) noexcept {
  if (std::cmp_greater_equal(index, registry.count)) {
    return std::nullopt;
  }
  const auto kEntry{rgf::process::ReadAt<RegistryEntry>(
      registry.data + (index * sizeof(RegistryEntry)))};
  if (!kEntry) {
    return std::unexpected{kEntry.error()};
  }
  return kEntry->object != 0
             ? FindPlayerWorld(kEntry->object, expectedTable, profile)
             : std::expected<std::optional<PlayerWorld>, std::error_code>{
                   std::nullopt};
}

[[nodiscard]] ObjectKind Kind(std::string_view name) noexcept {
  if (name == "CMinePuppetEntity") {
    return ObjectKind::Mine;
  }
  if (name == "CAutoTurretEntity") {
    return ObjectKind::Turret;
  }
  if (name == "CJammerItemEntity") {
    return ObjectKind::Jammer;
  }
  if (name == "CCarriableRodItemEntity") {
    return ObjectKind::Connector;
  }
  if (name == "CCarriableItemEntity") {
    return ObjectKind::CarriableItem;
  }
  if (name == "CCarriableFanItemEntity") {
    return ObjectKind::Fan;
  }
  if (name == "CFanEntity") {
    return ObjectKind::Fan;
  }
  if (name == "CTetrominoItemEntity") {
    return ObjectKind::Sigil;
  }
  if (name == "CSwitchEntity") {
    return ObjectKind::Switch;
  }
  if (name == "CPressurePlateEntity") {
    return ObjectKind::PressurePlate;
  }
  if (name == "CPuzzleArrangerEntity") {
    return ObjectKind::PuzzleArranger;
  }
  return ObjectKind::Unknown;
}

[[nodiscard]] std::expected<ObjectKind, std::error_code> ObjectType(
    std::uintptr_t object, const SceneProfile& profile) {
  const auto kTable{rgf::process::ReadAt<std::uintptr_t>(object)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kGetClass{rgf::process::ReadAt<GetClassFn>(*kTable)};
  if (!kGetClass) {
    return std::unexpected{kGetClass.error()};
  }
  const auto kClass{(*kGetClass)(std::bit_cast<const void*>(object))};
  const auto kNamePointer{
      rgf::process::ReadAt<std::uintptr_t>(kClass + profile.classNameOffset)};
  if (!kNamePointer) {
    return std::unexpected{kNamePointer.error()};
  }
  const auto kName{
      rgf::process::ReadAt<std::array<char, kClassNameBytes>>(*kNamePointer)};
  if (!kName) {
    return std::unexpected{kName.error()};
  }
  const auto kLength{std::ranges::find(*kName, '\0') - kName->begin()};
  return Kind(
      std::string_view{kName->data(), static_cast<std::size_t>(kLength)});
}

[[nodiscard]] std::expected<std::vector<SceneObject>, std::error_code> Objects(
    std::uintptr_t world, const SceneProfile& profile) {
  const auto kEntities{
      rgf::process::ReadAt<PointerArray>(world + profile.worldEntitiesOffset)};
  if (!kEntities) {
    return std::unexpected{kEntities.error()};
  }
  if (kEntities->count < 0 || kEntities->count > kMaximumEntities ||
      kEntities->capacity < kEntities->count) {
    return std::unexpected{std::make_error_code(std::errc::value_too_large)};
  }
  std::vector<SceneObject> objects;
  for (std::int32_t index{}; index < kEntities->count; ++index) {
    const auto kObject{rgf::process::ReadAt<std::uintptr_t>(
        kEntities->data +
        (static_cast<std::uintptr_t>(index) * sizeof(std::uintptr_t)))};
    if (!kObject) {
      return std::unexpected{kObject.error()};
    }
    if (*kObject == 0) {
      continue;
    }
    const auto kKind{ObjectType(*kObject, profile)};
    if (!kKind) {
      return std::unexpected{kKind.error()};
    }
    if (*kKind == ObjectKind::Unknown) {
      continue;
    }
    const auto kBounds{profile.bounds(*kObject)};
    if (!kBounds) {
      return std::unexpected{kBounds.error()};
    }
    if (*kBounds && (**kBounds).IsValid(kMaximumObjectSpan)) {
      objects.push_back(SceneObject{.bounds = **kBounds, .kind = *kKind});
    }
  }
  return objects;
}

}  // namespace

Scene::Scene(std::uintptr_t base, const SceneProfile& profile) noexcept
    : kBase_{base}, kProfile_{profile} {}

std::expected<std::optional<PlayerWorld>, std::error_code> Scene::World() {
  const auto kRegistry{
      rgf::process::ReadAt<PointerArray>(kBase_ + kProfile_.handleRegistryRva)};
  if (!kRegistry) {
    return std::unexpected{kRegistry.error()};
  }
  if (kRegistry->count < 0 || kRegistry->count > kMaximumHandles ||
      kRegistry->capacity < kRegistry->count) {
    return std::unexpected{std::make_error_code(std::errc::value_too_large)};
  }
  const auto kPlayerTable{kBase_ + kProfile_.playerTableRva};
  if (playerIndex_) {
    const auto kWorld{
        EntryWorld(*kRegistry, *playerIndex_, kPlayerTable, kProfile_)};
    if (!kWorld) {
      return std::unexpected{kWorld.error()};
    }
    if (*kWorld) {
      return *kWorld;
    }
    playerIndex_.reset();
  }
  for (std::int32_t index{}; index < kRegistry->count; ++index) {
    const auto kWorld{EntryWorld(*kRegistry, static_cast<std::uint32_t>(index),
                                 kPlayerTable, kProfile_)};
    if (!kWorld) {
      return std::unexpected{kWorld.error()};
    }
    if (*kWorld) {
      playerIndex_ = static_cast<std::uint32_t>(index);
      return *kWorld;
    }
  }
  return std::nullopt;
}

std::expected<std::optional<SceneFrame>, std::error_code> Scene::Capture(
    std::uintptr_t renderer, rgf::render::SurfaceSize surface) {
  if (kProfile_.position == nullptr || kProfile_.bounds == nullptr) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  const auto kAddress{renderer};
  const auto kPrimary{PrimaryRegion(surface, kAddress, kProfile_)};
  if (!kPrimary) {
    return std::unexpected{kPrimary.error()};
  }
  if (!*kPrimary) {
    return std::nullopt;
  }
  const auto kCamera{rgf::process::ReadAt<internal::Camera>(
      kAddress + kProfile_.rendererCameraOffset)};
  if (!kCamera) {
    return std::unexpected{kCamera.error()};
  }
  const auto kProjection{ViewProjection(*kCamera)};
  if (!kProjection || !FarPlane(*kCamera, kProfile_.minimumFarPlane)) {
    return std::nullopt;
  }
  const auto kWorld{World()};
  if (!kWorld) {
    return std::unexpected{kWorld.error()};
  }
  if (!*kWorld) {
    return std::optional{SceneFrame{}};
  }
  const auto kPlayerPlacement{kProfile_.position((*kWorld)->player)};
  if (!kPlayerPlacement) {
    return std::unexpected{kPlayerPlacement.error()};
  }
  const auto kCameraDelta{CameraOrigin(*kCamera) - *kPlayerPlacement};
  if (kCameraDelta.Dot(kCameraDelta) >
      kMaximumCameraDistance * kMaximumCameraDistance) {
    return std::nullopt;
  }
  auto objects{Objects((*kWorld)->world, kProfile_)};
  if (!objects) {
    return std::unexpected{objects.error()};
  }
  return std::optional{SceneFrame{.projection = *kProjection,
                                  .objects = std::move(*objects),
                                  .world = (*kWorld)->world,
                                  .renderer = kAddress}};
}

}  // namespace integrations::talos
