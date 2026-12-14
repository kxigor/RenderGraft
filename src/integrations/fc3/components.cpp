#include "internal/components.hpp"

#include <cstdint>
#include <optional>

#include "internal/bones.hpp"
#include "internal/class_registry.hpp"
#include "internal/layout.hpp"
#include "internal/limits.hpp"
#include "internal/read.hpp"

namespace integrations::fc3 {

namespace {

[[nodiscard]] bool CarriesAPose(std::uintptr_t component) noexcept {
  const std::optional<BoneTable> kBones{BonesOf(component)};

  return kBones && kBones->count != 0;
}

}  // namespace

std::optional<EngineArray> Components(std::uintptr_t entity) noexcept {
  return EngineArray::At(entity, kEntityComponentArray, kEntityComponentCount,
                         kMaxComponents);
}

std::optional<RigidComponent> FindRigidComponent(std::uintptr_t address,
                                                 bool posed) noexcept {
  return FirstComponent(
      address, [posed](std::uintptr_t part) -> std::optional<RigidComponent> {
        if (posed && !CarriesAPose(part)) {
          return std::nullopt;
        }

        const std::optional<rgf::math::Matrix4> kMatrix{
            Engine{part}.Field<rgf::math::Matrix4>(kComponentWorldMatrix)};
        if (!kMatrix || !kMatrix->IsRigid(kUnitTolerance, kAxisTolerance)) {
          return std::nullopt;
        }

        return RigidComponent{.address = part, .transform = *kMatrix};
      });
}

std::optional<std::uintptr_t> OwnerOfComponent(
    std::uintptr_t address) noexcept {
  const std::optional<std::uintptr_t> kHandle{
      Engine{address}.Pointer(kComponentOwnerHandle)};
  if (!kHandle) {
    return std::nullopt;
  }

  const std::optional<std::uintptr_t> kOwner{
      Engine{*kHandle}.Pointer(kHandleEntity)};
  if (!kOwner || *kOwner == address || !IsEntityClass(*kOwner)) {
    return std::nullopt;
  }

  return kOwner;
}

std::optional<rgf::math::Matrix4> ReadComponentWorldMatrix(
    std::uintptr_t address) noexcept {
  const std::optional<RigidComponent> kComponent{
      FindRigidComponent(address, false)};
  if (!kComponent) {
    return std::nullopt;
  }

  return kComponent->transform;
}

}  // namespace integrations::fc3
