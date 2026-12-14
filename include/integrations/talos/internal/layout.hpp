#pragma once

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <integrations/talos/internal/camera.hpp>
#include <integrations/talos/internal/input.hpp>
#include <rgf/math/aabb.hpp>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::talos::internal {

struct Entity;
struct Renderer;
struct Renderable;

using Set2DProjectionFn = void (*)(Renderer*);
using InputMessageFn = void (*)(const MSG*, std::int32_t);
using GetClassFn = std::uintptr_t (*)(const Entity*);

struct Placement {
  std::array<float, rgf::math::kOrder> rotation{};
  rgf::math::Vec3 position{};
};

using GetPlacementFn = Placement* (*)(const Entity*, Placement*);
using GetRenderableFn = const Renderable* (*)(const Entity*);
using GetWorldBoundsFn = rgf::math::Aabb* (*)(const Renderable*,
                                              rgf::math::Aabb*);

// Steam Talos build 440323, Windows x64, Talos.exe SHA-256
// f9f500f51899462cf7171ac5b737ad5b4fdf3e45b9b2f050f6ef1660139d9a38.
// These addresses were checked against Ghidra and the running Vulkan process.
inline constexpr std::uintptr_t kVulkanHandlesRva{0x1f7e130};
inline constexpr std::uintptr_t kPresentQueueRva{0x1f7e488};
inline constexpr std::uintptr_t kPresentFamilyRva{0x1ddf274};
inline constexpr std::uintptr_t kPresentSlotRva{0x1f7e870};
inline constexpr std::uintptr_t kDestroySwapchainSlotRva{0x1f7e858};
inline constexpr std::uintptr_t kSurfaceFormatRva{0x1f7e588};
inline constexpr std::uintptr_t kSurfaceExtentRva{0x1f7efbc};
inline constexpr std::uintptr_t kMinimumImagesRva{0x1f7e7f0};
inline constexpr std::uintptr_t kPresentCodeRva{0x1039730};
inline constexpr std::uintptr_t kSet2DProjectionRva{0xa49260};
inline constexpr std::uintptr_t kHandleRegistryRva{0x1dc69b0};
inline constexpr std::uintptr_t kPlayerTableRva{0x1455e90};
inline constexpr std::uintptr_t kInputMessageRva{0xfd7180};
inline constexpr std::uintptr_t kInputControllerRva{0x1f7a2b0};
inline constexpr std::size_t kInputKeyCount{114};

struct InputKeys {
  std::uintptr_t data{};
  std::int32_t count{};
  std::int32_t capacity{};
};

inline constexpr std::uintptr_t kEntityWorldOffset{0x30};
inline constexpr std::uintptr_t kWorldEntitiesOffset{0x68};
inline constexpr std::uintptr_t kWorldNetworkOffset{0x200};
inline constexpr std::size_t kPlacementSlot{21};
inline constexpr std::size_t kRenderableSlot{25};
inline constexpr std::size_t kWorldBoundsSlot{23};
inline constexpr std::uintptr_t kClassNameOffset{0x10};
inline constexpr std::uintptr_t kRendererCameraOffset{0x3668};
inline constexpr std::uintptr_t kRendererRegionOffset{0x46b0};
inline constexpr std::uintptr_t kRegionRectanglesOffset{0x10};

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

inline constexpr std::size_t kRegistryEntrySize{0x18};

static_assert(sizeof(RegistryEntry) == kRegistryEntrySize);

}  // namespace integrations::talos::internal
