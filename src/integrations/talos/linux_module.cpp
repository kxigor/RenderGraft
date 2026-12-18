#include <elf.h>

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <expected>
#include <integrations/talos/internal/linux_layout.hpp>
#include <integrations/talos/module.hpp>
#include <rgf/process/memory.hpp>
#include <system_error>

namespace integrations::talos {
namespace {

[[nodiscard]] std::error_code Unsupported() noexcept {
  return std::make_error_code(std::errc::not_supported);
}

[[nodiscard]] std::expected<void, std::error_code> CheckImage(
    std::uintptr_t base) noexcept {
  const auto kHeader{rgf::process::ReadAt<Elf64_Ehdr>(base)};
  if (!kHeader) {
    return std::unexpected{kHeader.error()};
  }
  if (std::memcmp(&kHeader->e_ident[0], ELFMAG, SELFMAG) != 0 ||
      kHeader->e_ident[EI_CLASS] != ELFCLASS64 ||
      kHeader->e_machine != EM_X86_64 ||
      kHeader->e_entry != internal::kExpectedEntryPoint) {
    return std::unexpected{Unsupported()};
  }

  const auto kBuildId{rgf::process::ReadAt<std::array<std::uint8_t, 20>>(
      base + internal::kBuildIdRva)};
  if (!kBuildId) {
    return std::unexpected{kBuildId.error()};
  }
  if (*kBuildId != internal::kExpectedBuildId) {
    return std::unexpected{Unsupported()};
  }

  const auto kCode{rgf::process::ReadAt<std::array<std::uint8_t, 8>>(
      base + internal::kPresentCodeRva)};
  if (!kCode) {
    return std::unexpected{kCode.error()};
  }
  return *kCode == internal::kExpectedPresentCode
             ? std::expected<void, std::error_code>{}
             : std::unexpected{Unsupported()};
}

[[nodiscard]] std::expected<rgf::render::vulkan::DeviceInfo, std::error_code>
ReadDevice(std::uintptr_t base) noexcept {
  const auto kInstance{
      rgf::process::ReadAt<VkInstance>(base + internal::kInstanceRva)};
  const auto kPhysicalDevice{rgf::process::ReadAt<VkPhysicalDevice>(
      base + internal::kPhysicalDeviceRva)};
  const auto kDevice{
      rgf::process::ReadAt<VkDevice>(base + internal::kDeviceRva)};
  const auto kQueue{
      rgf::process::ReadAt<VkQueue>(base + internal::kPresentQueueRva)};
  const auto kFamily{
      rgf::process::ReadAt<std::uint32_t>(base + internal::kPresentFamilyRva)};
  if (!kInstance) {
    return std::unexpected{kInstance.error()};
  }
  if (!kPhysicalDevice) {
    return std::unexpected{kPhysicalDevice.error()};
  }
  if (!kDevice) {
    return std::unexpected{kDevice.error()};
  }
  if (!kQueue) {
    return std::unexpected{kQueue.error()};
  }
  if (!kFamily) {
    return std::unexpected{kFamily.error()};
  }
  return rgf::render::vulkan::DeviceInfo{.instance = *kInstance,
                                         .physicalDevice = *kPhysicalDevice,
                                         .device = *kDevice,
                                         .queue = *kQueue,
                                         .queueFamily = *kFamily};
}

}  // namespace

std::expected<Module, std::error_code> Module::Locate() {
  const auto kBase{rgf::process::ModuleBase(nullptr)};
  if (!kBase) {
    return std::unexpected{kBase.error()};
  }
  const auto kImage{CheckImage(*kBase)};
  if (!kImage) {
    return std::unexpected{kImage.error()};
  }
  return ReadDevice(*kBase).transform(
      [kBase](const rgf::render::vulkan::DeviceInfo& device) {
        return Module{*kBase, device};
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
      std::bit_cast<void**>(kBase_ + internal::kPresentSlotRva)};
}

rgf::hook::Vtable Module::DestroySwapchainTable() const noexcept {
  return rgf::hook::Vtable{
      std::bit_cast<void**>(kBase_ + internal::kDestroySwapchainSlotRva)};
}

std::expected<VkExtent2D, std::error_code> Module::Extent() const noexcept {
  const auto kWidth{
      rgf::process::ReadAt<std::uint32_t>(kBase_ + internal::kSurfaceWidthRva)};
  const auto kHeight{rgf::process::ReadAt<std::uint32_t>(
      kBase_ + internal::kSurfaceHeightRva)};
  if (!kWidth) {
    return std::unexpected{kWidth.error()};
  }
  if (!kHeight) {
    return std::unexpected{kHeight.error()};
  }
  return VkExtent2D{.width = *kWidth, .height = *kHeight};
}

std::expected<rgf::render::vulkan::PresentFrame, std::error_code> Module::Frame(
    const VkPresentInfoKHR& present) const noexcept {
  if (present.swapchainCount != 1 || present.pSwapchains == nullptr ||
      present.pImageIndices == nullptr ||
      (present.waitSemaphoreCount != 0 && present.pWaitSemaphores == nullptr)) {
    return std::unexpected{Unsupported()};
  }
  const auto kFormat{
      rgf::process::ReadAt<VkFormat>(kBase_ + internal::kSurfaceFormatRva)};
  const auto kExtent{Extent()};
  const auto kMinimum{rgf::process::ReadAt<std::uint32_t>(
      kBase_ + internal::kMinimumImagesRva)};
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
