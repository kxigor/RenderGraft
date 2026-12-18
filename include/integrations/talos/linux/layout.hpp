#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <rgf/math/aabb.hpp>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::talos::linux_profile {

struct Entity;
struct Renderable;

struct Placement {
  std::array<float, rgf::math::kOrder> rotation{};
  rgf::math::Vec3 position{};
};

// System V passes these aggregate return buffers before the entity pointer.
using GetPlacementFn = Placement* (*)(Placement*, const Entity*);
using GetRenderableFn = const Renderable* (*)(const Entity*);
using GetWorldBoundsFn = rgf::math::Aabb* (*)(rgf::math::Aabb*,
                                              const Renderable*);

inline constexpr std::uintptr_t kHandleRegistryRva{0x4105ff0};
inline constexpr std::uintptr_t kPlayerTableRva{0x28b65b0};
inline constexpr std::uintptr_t kActiveRendererRva{0x3e772a0};
inline constexpr std::uintptr_t kRendererTableRva{0x2ec7ef0};
inline constexpr std::uintptr_t kDrawIndexedSlotRva{0x4193538};
inline constexpr std::uintptr_t kEntityWorldOffset{0x30};
inline constexpr std::uintptr_t kWorldEntitiesOffset{0x68};
inline constexpr std::uintptr_t kWorldNetworkOffset{0x200};
inline constexpr std::size_t kPlacementSlot{22};
inline constexpr std::size_t kRenderableSlot{26};
inline constexpr std::size_t kWorldBoundsSlot{24};
inline constexpr std::uintptr_t kClassNameOffset{0x10};
inline constexpr std::uintptr_t kRendererCameraOffset{0x3668};
inline constexpr std::uintptr_t kRendererRegionOffset{0x46b0};
inline constexpr std::uintptr_t kRegionRectanglesOffset{0x10};
// The foreground pass clips at 100 units; the world camera has a long range.
inline constexpr float kMinimumWorldFarPlane{1000.0F};

// Steam native Linux x64 ELF ET_EXEC (base 0x400000), GNU build-id
// ae65668313bb3f3c4fe60620472595931e464c6c.
// Verified statically via objdump and live against the running Talos Vulkan
// process.
inline constexpr std::uintptr_t kExpectedEntryPoint{0xe9ce2e};
inline constexpr std::uintptr_t kBuildIdRva{0x2bc};
inline constexpr std::array<std::uint8_t, 20> kExpectedBuildId{
    0xae, 0x65, 0x66, 0x83, 0x13, 0xbb, 0x3f, 0x3c, 0x4f, 0xe6,
    0x06, 0x20, 0x47, 0x25, 0x95, 0x93, 0x1e, 0x46, 0x4c, 0x6c};

inline constexpr std::uintptr_t kPresentCodeRva{0x2206e70};
inline constexpr std::array<std::uint8_t, 8> kExpectedPresentCode{
    0x48, 0x8b, 0x3d, 0xd9, 0xc0, 0xf8, 0x01, 0xbb};

inline constexpr std::uintptr_t kPhysicalDeviceRva{0x4193380};
inline constexpr std::uintptr_t kDeviceRva{0x4193390};
inline constexpr std::uintptr_t kInstanceRva{0x41933a0};
inline constexpr std::uintptr_t kPresentQueueRva{0x4192f50};
inline constexpr std::uintptr_t kPresentFamilyRva{0x3703590};

inline constexpr std::uintptr_t kPresentSlotRva{0x4193428};
inline constexpr std::uintptr_t kDestroySwapchainSlotRva{0x4193440};

inline constexpr std::uintptr_t kNextEventSlotRva{0x4149680};
inline constexpr std::uintptr_t kEventDataSlotRva{0x41496a0};
inline constexpr std::uintptr_t kInputCodeRva{0x1ff4f37};
inline constexpr std::array<std::uint8_t, 6> kExpectedInputCode{
    0xff, 0x15, 0x43, 0x47, 0x15, 0x02};

inline constexpr std::uintptr_t kMinimumImagesRva{0x4192c80};
inline constexpr std::uintptr_t kSurfaceFormatRva{0x4192f20};
inline constexpr std::uintptr_t kSurfaceWidthRva{0x4198d50};
inline constexpr std::uintptr_t kSurfaceHeightRva{0x4198d40};

}  // namespace integrations::talos::linux_profile
