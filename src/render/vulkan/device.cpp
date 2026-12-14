#include <algorithm>
#include <rgf/core/cast.hpp>
#include <rgf/render/vulkan/device.hpp>
#include <utility>
#include <vector>

namespace rgf::render::vulkan {
namespace {

[[nodiscard]] ImageFunctions LoadImages(PFN_vkGetDeviceProcAddr resolve,
                                        VkDevice device) noexcept {
  return ImageFunctions{
      .getSwapchainImages = core::PointerCast<PFN_vkGetSwapchainImagesKHR>(
          resolve(device, "vkGetSwapchainImagesKHR")),
      .createRenderPass = core::PointerCast<PFN_vkCreateRenderPass>(
          resolve(device, "vkCreateRenderPass")),
      .destroyRenderPass = core::PointerCast<PFN_vkDestroyRenderPass>(
          resolve(device, "vkDestroyRenderPass")),
      .createImageView = core::PointerCast<PFN_vkCreateImageView>(
          resolve(device, "vkCreateImageView")),
      .destroyImageView = core::PointerCast<PFN_vkDestroyImageView>(
          resolve(device, "vkDestroyImageView")),
      .createFramebuffer = core::PointerCast<PFN_vkCreateFramebuffer>(
          resolve(device, "vkCreateFramebuffer")),
      .destroyFramebuffer = core::PointerCast<PFN_vkDestroyFramebuffer>(
          resolve(device, "vkDestroyFramebuffer"))};
}

[[nodiscard]] CommandFunctions LoadCommands(PFN_vkGetDeviceProcAddr resolve,
                                            VkDevice device) noexcept {
  return CommandFunctions{
      .createPool = core::PointerCast<PFN_vkCreateCommandPool>(
          resolve(device, "vkCreateCommandPool")),
      .destroyPool = core::PointerCast<PFN_vkDestroyCommandPool>(
          resolve(device, "vkDestroyCommandPool")),
      .allocate = core::PointerCast<PFN_vkAllocateCommandBuffers>(
          resolve(device, "vkAllocateCommandBuffers")),
      .reset = core::PointerCast<PFN_vkResetCommandBuffer>(
          resolve(device, "vkResetCommandBuffer")),
      .begin = core::PointerCast<PFN_vkBeginCommandBuffer>(
          resolve(device, "vkBeginCommandBuffer")),
      .end = core::PointerCast<PFN_vkEndCommandBuffer>(
          resolve(device, "vkEndCommandBuffer")),
      .beginPass = core::PointerCast<PFN_vkCmdBeginRenderPass>(
          resolve(device, "vkCmdBeginRenderPass")),
      .endPass = core::PointerCast<PFN_vkCmdEndRenderPass>(
          resolve(device, "vkCmdEndRenderPass"))};
}

[[nodiscard]] SyncFunctions LoadSync(PFN_vkGetDeviceProcAddr resolve,
                                     VkDevice device) noexcept {
  return SyncFunctions{
      .createSemaphore = core::PointerCast<PFN_vkCreateSemaphore>(
          resolve(device, "vkCreateSemaphore")),
      .destroySemaphore = core::PointerCast<PFN_vkDestroySemaphore>(
          resolve(device, "vkDestroySemaphore")),
      .createFence = core::PointerCast<PFN_vkCreateFence>(
          resolve(device, "vkCreateFence")),
      .destroyFence = core::PointerCast<PFN_vkDestroyFence>(
          resolve(device, "vkDestroyFence")),
      .waitFences = core::PointerCast<PFN_vkWaitForFences>(
          resolve(device, "vkWaitForFences")),
      .resetFences = core::PointerCast<PFN_vkResetFences>(
          resolve(device, "vkResetFences")),
      .submit = core::PointerCast<PFN_vkQueueSubmit>(
          resolve(device, "vkQueueSubmit")),
      .waitIdle = core::PointerCast<PFN_vkQueueWaitIdle>(
          resolve(device, "vkQueueWaitIdle"))};
}

[[nodiscard]] std::expected<void, std::error_code> CheckQueue(
    const Loader& loader, const DeviceInfo& info) {
  const auto kQuery{
      core::PointerCast<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(
          loader.Get()(info.instance,
                       "vkGetPhysicalDeviceQueueFamilyProperties"))};
  if (kQuery == nullptr) {
    return std::unexpected{
        std::make_error_code(std::errc::function_not_supported)};
  }
  std::uint32_t count{};
  kQuery(info.physicalDevice, &count, nullptr);
  if (info.queueFamily >= count) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  std::vector<VkQueueFamilyProperties> families;
  families.resize(count);
  kQuery(info.physicalDevice, &count, families.data());
  if ((families.at(info.queueFamily).queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) {
    return std::unexpected{std::make_error_code(std::errc::not_supported)};
  }
  return {};
}

}  // namespace

bool ImageFunctions::Available() const noexcept {
  return getSwapchainImages != nullptr && createRenderPass != nullptr &&
         destroyRenderPass != nullptr && createImageView != nullptr &&
         destroyImageView != nullptr && createFramebuffer != nullptr &&
         destroyFramebuffer != nullptr;
}

bool CommandFunctions::Available() const noexcept {
  return createPool != nullptr && destroyPool != nullptr &&
         allocate != nullptr && reset != nullptr && begin != nullptr &&
         end != nullptr && beginPass != nullptr && endPass != nullptr;
}

bool SyncFunctions::Available() const noexcept {
  return createSemaphore != nullptr && destroySemaphore != nullptr &&
         createFence != nullptr && destroyFence != nullptr &&
         waitFences != nullptr && resetFences != nullptr && submit != nullptr &&
         waitIdle != nullptr;
}

std::expected<Device, std::error_code> Device::Bind(const DeviceInfo& info) {
  if (info.instance == VK_NULL_HANDLE ||
      info.physicalDevice == VK_NULL_HANDLE || info.device == VK_NULL_HANDLE ||
      info.queue == VK_NULL_HANDLE) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  auto loader{Loader::Open()};
  if (!loader) {
    return std::unexpected{loader.error()};
  }
  const auto kQueue{CheckQueue(*loader, info)};
  if (!kQueue) {
    return std::unexpected{kQueue.error()};
  }
  const auto kResolve{core::PointerCast<PFN_vkGetDeviceProcAddr>(
      loader->Get()(info.instance, "vkGetDeviceProcAddr"))};
  if (kResolve == nullptr) {
    return std::unexpected{
        std::make_error_code(std::errc::function_not_supported)};
  }
  const DeviceFunctions kFunctions{
      .images = LoadImages(kResolve, info.device),
      .commands = LoadCommands(kResolve, info.device),
      .sync = LoadSync(kResolve, info.device),
      .resolve = kResolve};
  if (!kFunctions.images.Available() || !kFunctions.commands.Available() ||
      !kFunctions.sync.Available()) {
    return std::unexpected{
        std::make_error_code(std::errc::function_not_supported)};
  }
  return Device{std::move(*loader), info, kFunctions};
}

Device::Device(Loader loader, DeviceInfo info,
               DeviceFunctions functions) noexcept
    : loader_{std::move(loader)}, kInfo_{info}, kFunctions_{functions} {}

const DeviceInfo& Device::Get() const noexcept { return kInfo_; }
const DeviceFunctions& Device::Functions() const noexcept {
  return kFunctions_;
}

PFN_vkVoidFunction Device::Function(const char* name) const noexcept {
  const auto kFunction{kFunctions_.resolve(kInfo_.device, name)};
  return kFunction != nullptr ? kFunction
                              : loader_.Get()(kInfo_.instance, name);
}

}  // namespace rgf::render::vulkan
