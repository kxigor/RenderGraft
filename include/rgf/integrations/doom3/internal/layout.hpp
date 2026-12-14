#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <rgf/core/calling_convention.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::doom3::internal {

struct Actor;
struct Physics;

inline constexpr std::size_t kKeyCount{254};

inline constexpr std::size_t kAxisCount{3};
inline constexpr std::uintptr_t kEntityHealthOffset{0xbc};
inline constexpr std::uintptr_t kEntityFlagsOffset{0xc0};

struct Angles {
  float pitch{};
  float yaw{};
  float roll{};
};

struct Basis {
  [[nodiscard]] math::Vec3 Project(const math::Vec3& vector) const noexcept {
    return math::Vec3{.x = axes.at(0).Dot(vector),
                      .y = axes.at(1).Dot(vector),
                      .z = axes.at(2).Dot(vector)};
  }

  std::array<math::Vec3, kAxisCount> axes{};
};

struct Link {
  std::uint32_t head{};
  std::uint32_t next{};
  std::uint32_t previous{};
  std::uint32_t owner{};
};

struct EntityState {
  std::uint32_t table{};
  std::int32_t number{};
  std::array<std::byte, kEntityHealthOffset - (2 * sizeof(std::uint32_t))>
      reserved{};
  std::int32_t health{};
  std::uint32_t flags{};
};

struct PlayerControl {
  std::uint8_t noclip{};
  std::uint8_t godmode{};
  std::uint8_t spawned{};
  std::uint8_t reserved{};
  Angles spawnAngles{};
  Angles viewAngles{};
  Angles commandAngles{};
};

struct GameState {
  std::uint8_t cinematic{};
  std::uint8_t skipCinematic{};
  std::array<std::byte, 2> reserved{};
  std::int32_t frame{};
  std::int32_t previousTime{};
  std::int32_t time{};
};

struct RenderView {
  std::int32_t identity{};
  std::int32_t x{};
  std::int32_t y{};
  std::int32_t width{};
  std::int32_t height{};
  float horizontalFov{};
  float verticalFov{};
  math::Vec3 origin{};
  Basis axis{};
};

struct MousePosition {
  std::int32_t x{};
  std::int32_t y{};
};

struct InputState {
  std::array<std::uint8_t, kKeyCount> keys{};
  MousePosition mouse{};
  bool focused{};
};

struct TypeRange {
  std::int32_t first{};
  std::int32_t last{};
};

using UpdateViewAnglesFn = void(RGF_ENGINE_CALL*)(Actor*, std::uintptr_t);
using UpdateDeltaViewAnglesFn = void(RGF_ENGINE_CALL*)(Actor*, std::uintptr_t,
                                                       const Angles*);
using GetViewPosFn = void(RGF_ENGINE_CALL*)(const Actor*, std::uintptr_t,
                                            math::Vec3*, Basis*);
using GetEyePositionFn = void(RGF_ENGINE_CALL*)(const Actor*, std::uintptr_t,
                                                math::Vec3*);
using CanSeeFn = bool(RGF_ENGINE_CALL*)(const Actor*, std::uintptr_t,
                                        const Actor*, bool);
using DrawGameFn = bool(RGF_ENGINE_CALL*)(std::uintptr_t, std::uintptr_t,
                                          std::int32_t);
using GetTypeFn = std::uintptr_t(RGF_ENGINE_CALL*)(const Actor*,
                                                   std::uintptr_t);
using ReactionToFn = std::int32_t(RGF_ENGINE_CALL*)(const Actor*,
                                                    std::uintptr_t,
                                                    const Actor*);
using InhibitUsercmdFn = void(RGF_ENGINE_CALL*)(std::uintptr_t, std::uintptr_t,
                                                std::int32_t, bool);

// Steam Doom 3 1.3.1, Windows x86. gamex86.dll SHA-256
// 2033495fb81be156c1e27eebf1ff0d7f227ecdc8c7759fea9fd052348aa08350.
// Offsets were checked against Ghidra and the running Steam process.
inline constexpr std::uintptr_t kUpdateViewAnglesRva{0x72c20};
inline constexpr std::uintptr_t kUpdateDeltaViewAnglesRva{0x72b80};
inline constexpr std::uintptr_t kGetViewPosRva{0x76680};
inline constexpr std::uintptr_t kGetEyePositionRva{0xfc30};
inline constexpr std::uintptr_t kCanSeeRva{0x12ef0};
inline constexpr std::uintptr_t kDrawGameRva{0x361b0};
inline constexpr std::uintptr_t kReactionToRva{0xb22b0};
inline constexpr std::uintptr_t kAiTypeRangeRva{0x4dd914};
inline constexpr std::uintptr_t kTypeIndexOffset{0x2c};
inline constexpr std::uintptr_t kNameOffset{0x48};
inline constexpr std::uintptr_t kRenderViewOffset{0xa4};
inline constexpr std::size_t kRenderViewOriginOffset{0x1c};
inline constexpr std::size_t kRenderViewAxisOffset{0x28};
inline constexpr std::size_t kRenderViewPrefixSize{0x4c};
inline constexpr std::uintptr_t kPhysicsOffset{0x248};
inline constexpr std::uintptr_t kPhysicsBoundsSlot{13};
inline constexpr std::uintptr_t kPhysicsOriginSlot{32};
inline constexpr std::uintptr_t kPhysicsAxisSlot{33};
inline constexpr std::uintptr_t kEntitiesRva{0x1eead4};
inline constexpr std::uintptr_t kSpawnIdsRva{0x1f2ad4};
inline constexpr std::uintptr_t kGameStateRva{0x43f408};
inline constexpr std::uintptr_t kMultiplayerRva{0x43f420};
inline constexpr std::uintptr_t kLocalClientRva{0x43f424};
inline constexpr std::uintptr_t kCameraRva{0x43f484};
inline constexpr std::uintptr_t kMinPitchRva{0x1e681c};
inline constexpr std::uintptr_t kMaxPitchRva{0x1e6850};
inline constexpr std::uintptr_t kEnemyListOffset{0x910};
inline constexpr std::uintptr_t kPlayerControlOffset{0x1214};
inline constexpr std::uintptr_t kViewAnglesOffset{0x1224};
inline constexpr std::uintptr_t kObjectiveOffset{0x141c};
inline constexpr std::uintptr_t kSpectatingOffset{0x1493};
inline constexpr std::uintptr_t kGravityBasisOffset{0x1598};
inline constexpr std::uintptr_t kCentreViewOffset{0x1818};
inline constexpr std::uintptr_t kInfluenceOffset{0x1838};
inline constexpr std::uintptr_t kPrivateCameraOffset{0x184c};
inline constexpr std::uintptr_t kFocusUiOffset{0x1c58};
inline constexpr std::uintptr_t kCvarFloatOffset{0x28};
inline constexpr std::uintptr_t kInputRva{0xcde550};
inline constexpr std::uintptr_t kInputTableRva{0x358914};
inline constexpr std::uintptr_t kKeyStateOffset{0x194};
inline constexpr std::uintptr_t kMousePositionOffset{0xac0};
inline constexpr std::uintptr_t kInhibitUsercmdRva{0x602f0};
inline constexpr std::int32_t kMenuInputSubsystem{2};
inline constexpr std::size_t kInsertKey{143};
inline constexpr std::size_t kMouse1Key{187};
inline constexpr std::size_t kMouse2Key{188};
inline constexpr std::uintptr_t kMouse4Key{190};
inline constexpr std::uint32_t kHiddenFlag{8};
inline constexpr std::int32_t kMaxEntities{4096};
inline constexpr unsigned kEntityNumberBits{12};

static_assert(offsetof(EntityState, health) == kEntityHealthOffset);
static_assert(offsetof(EntityState, flags) == kEntityFlagsOffset);
static_assert(offsetof(PlayerControl, viewAngles) ==
              kViewAnglesOffset - kPlayerControlOffset);
static_assert(sizeof(Basis) == kAxisCount * sizeof(math::Vec3));
static_assert(sizeof(Angles) == sizeof(math::Vec3));
static_assert(offsetof(RenderView, origin) == kRenderViewOriginOffset);
static_assert(offsetof(RenderView, axis) == kRenderViewAxisOffset);
static_assert(sizeof(RenderView) == kRenderViewPrefixSize);

}  // namespace rgf::integrations::doom3::internal
