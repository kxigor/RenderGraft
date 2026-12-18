#include "module.hpp"

#include <windows.h>

#include <array>
#include <bit>
#include <cstdint>
#include <expected>
#include <integrations/talos/module.hpp>
#include <integrations/talos/windows/layout.hpp>
#include <rgf/core/cast.hpp>
#include <rgf/process/memory.hpp>
#include <rgf/win/error.hpp>
#include <utility>

namespace integrations::talos {
namespace {

[[nodiscard]] std::error_code Unsupported() noexcept {
  return std::make_error_code(std::errc::not_supported);
}

[[nodiscard]] std::expected<void, std::error_code> CheckImage(
    std::uintptr_t base) noexcept {
  const auto kDos{rgf::process::ReadAt<IMAGE_DOS_HEADER>(base)};
  if (!kDos) {
    return std::unexpected{kDos.error()};
  }
  constexpr LONG kMaxHeaderOffset{4096};
  if (kDos->e_magic != IMAGE_DOS_SIGNATURE || kDos->e_lfanew < 0 ||
      kDos->e_lfanew > kMaxHeaderOffset) {
    return std::unexpected{Unsupported()};
  }
  const auto kHeader{rgf::process::ReadAt<IMAGE_NT_HEADERS64>(
      base + static_cast<std::uintptr_t>(kDos->e_lfanew))};
  if (!kHeader) {
    return std::unexpected{kHeader.error()};
  }
  constexpr std::uint32_t kTimestamp{0x5cfa2283};
  constexpr std::uint32_t kSize{0x2800000};
  constexpr std::uint32_t kEntry{0x1094878};
  if (kHeader->Signature != IMAGE_NT_SIGNATURE ||
      kHeader->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
      kHeader->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
      kHeader->FileHeader.TimeDateStamp != kTimestamp ||
      kHeader->OptionalHeader.SizeOfImage != kSize ||
      kHeader->OptionalHeader.AddressOfEntryPoint != kEntry) {
    return std::unexpected{Unsupported()};
  }
  constexpr std::array<std::uint8_t, 8> kPresent{0x48, 0x89, 0x5c, 0x24,
                                                 0x18, 0x55, 0x56, 0x57};
  const auto kCode{rgf::process::ReadAt<std::array<std::uint8_t, 8>>(
      base + windows_profile::kPresentCodeRva)};
  if (!kCode) {
    return std::unexpected{kCode.error()};
  }
  return *kCode == kPresent ? std::expected<void, std::error_code>{}
                            : std::unexpected{Unsupported()};
}

struct VulkanHandles {
  VkInstance instance{VK_NULL_HANDLE};
  VkDevice device{VK_NULL_HANDLE};
  VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
};

[[nodiscard]] std::expected<rgf::render::vulkan::DeviceInfo, std::error_code>
ReadDevice(std::uintptr_t base) noexcept {
  const auto kHandles{rgf::process::ReadAt<VulkanHandles>(
      base + windows_profile::kVulkanHandlesRva)};
  const auto kQueue{
      rgf::process::ReadAt<VkQueue>(base + windows_profile::kPresentQueueRva)};
  const auto kFamily{rgf::process::ReadAt<std::uint32_t>(
      base + windows_profile::kPresentFamilyRva)};
  if (!kHandles) {
    return std::unexpected{kHandles.error()};
  }
  if (!kQueue) {
    return std::unexpected{kQueue.error()};
  }
  if (!kFamily) {
    return std::unexpected{kFamily.error()};
  }
  return rgf::render::vulkan::DeviceInfo{
      .instance = kHandles->instance,
      .physicalDevice = kHandles->physicalDevice,
      .device = kHandles->device,
      .queue = *kQueue,
      .queueFamily = *kFamily};
}

}  // namespace

std::expected<Module, std::error_code> Module::Locate() {
  HMODULE executable{};
  if (GetModuleHandleExW(
          /*dwFlags = */ GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
          /*lpModuleName = */ nullptr, /*phModule = */ &executable) == FALSE) {
    return std::unexpected{rgf::win::LastError()};
  }
  const auto kBase{rgf::core::PointerCast<std::uintptr_t>(executable)};
  const auto kImage{CheckImage(kBase)};
  if (!kImage) {
    return std::unexpected{kImage.error()};
  }
  return ReadDevice(kBase).transform(
      [kBase](const rgf::render::vulkan::DeviceInfo& device) {
        return Module{kBase, device};
      });
}

Module::Module(std::uintptr_t base,
               rgf::render::vulkan::DeviceInfo device) noexcept
    : kBase_{base}, kDevice_{device} {}

std::uintptr_t Module::Base() const noexcept { return kBase_; }

const rgf::render::vulkan::DeviceInfo& Module::Device() const noexcept {
  return kDevice_;
}

rgf::hook::Vtable Module::PresentTable() const noexcept {
  return rgf::hook::Vtable{
      std::bit_cast<void**>(kBase_ + windows_profile::kPresentSlotRva)};
}

rgf::hook::Vtable Module::DestroySwapchainTable() const noexcept {
  return rgf::hook::Vtable{std::bit_cast<void**>(
      kBase_ + windows_profile::kDestroySwapchainSlotRva)};
}

windows_profile::Set2DProjectionFn windows_profile::Set2DProjection(
    const Module& module) noexcept {
  return std::bit_cast<windows_profile::Set2DProjectionFn>(
      module.Base() + windows_profile::kSet2DProjectionRva);
}

windows_profile::InputMessageFn windows_profile::InputMessage(
    const Module& module) noexcept {
  return std::bit_cast<windows_profile::InputMessageFn>(
      module.Base() + windows_profile::kInputMessageRva);
}

std::expected<VkExtent2D, std::error_code> Module::Extent() const noexcept {
  return rgf::process::ReadAt<VkExtent2D>(kBase_ +
                                          windows_profile::kSurfaceExtentRva);
}

std::expected<void, std::error_code> windows_profile::ClearInput(
    const Module& module) noexcept {
  const auto kController{rgf::process::ReadAt<std::uintptr_t>(
      module.Base() + windows_profile::kInputControllerRva)};
  if (!kController) {
    return std::unexpected{kController.error()};
  }
  constexpr std::array<std::uintptr_t, 3> kBuffers{0x30, 0x48, 0x60};
  constexpr std::array<std::uint32_t, windows_profile::kInputKeyCount>
      kReleased{};
  for (const auto kOffset : kBuffers) {
    const auto kKeys{rgf::process::ReadAt<windows_profile::InputKeys>(
        *kController + kOffset)};
    if (!kKeys) {
      return std::unexpected{kKeys.error()};
    }
    if (std::cmp_not_equal(kKeys->count, kReleased.size()) ||
        kKeys->capacity < kKeys->count) {
      return std::unexpected{Unsupported()};
    }
    const auto kCleared{rgf::process::WriteAt(kKeys->data, kReleased)};
    if (!kCleared) {
      return kCleared;
    }
  }
  constexpr std::uintptr_t kMouseDeltaOffset{0xa4};
  constexpr std::array<std::uint32_t, 3> kMouseReleased{};
  return rgf::process::WriteAt(*kController + kMouseDeltaOffset,
                               kMouseReleased);
}

std::expected<rgf::render::vulkan::PresentFrame, std::error_code> Module::Frame(
    const VkPresentInfoKHR& present) const noexcept {
  if (present.swapchainCount != 1 || present.pSwapchains == nullptr ||
      present.pImageIndices == nullptr ||
      (present.waitSemaphoreCount != 0 && present.pWaitSemaphores == nullptr)) {
    return std::unexpected{Unsupported()};
  }
  const auto kFormat{rgf::process::ReadAt<VkFormat>(
      kBase_ + windows_profile::kSurfaceFormatRva)};
  const auto kExtent{rgf::process::ReadAt<VkExtent2D>(
      kBase_ + windows_profile::kSurfaceExtentRva)};
  const auto kMinimum{rgf::process::ReadAt<std::uint32_t>(
      kBase_ + windows_profile::kMinimumImagesRva)};
  if (!kFormat) {
    return std::unexpected{kFormat.error()};
  }
  if (!kExtent) {
    return std::unexpected{kExtent.error()};
  }
  if (!kMinimum) {
    return std::unexpected{kMinimum.error()};
  }
  return rgf::render::vulkan::PresentFrame{
      .surface = {.swapchain = *present.pSwapchains,
                  .format = *kFormat,
                  .extent = *kExtent,
                  .minimumImages = *kMinimum},
      .image = *present.pImageIndices,
      .waits = {present.pWaitSemaphores, present.waitSemaphoreCount}};
}

}  // namespace integrations::talos
