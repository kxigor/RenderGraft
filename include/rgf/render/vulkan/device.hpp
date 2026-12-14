#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <expected>
#include <rgf/render/vulkan/loader.hpp>
#include <system_error>

namespace rgf::render::vulkan {

struct DeviceInfo {
  VkInstance instance{VK_NULL_HANDLE};
  VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
  VkDevice device{VK_NULL_HANDLE};
  VkQueue queue{VK_NULL_HANDLE};
  std::uint32_t queueFamily{};
};

struct ImageFunctions {
  PFN_vkGetSwapchainImagesKHR getSwapchainImages{};
  PFN_vkCreateRenderPass createRenderPass{};
  PFN_vkDestroyRenderPass destroyRenderPass{};
  PFN_vkCreateImageView createImageView{};
  PFN_vkDestroyImageView destroyImageView{};
  PFN_vkCreateFramebuffer createFramebuffer{};
  PFN_vkDestroyFramebuffer destroyFramebuffer{};

  [[nodiscard]] bool Available() const noexcept;
};

struct CommandFunctions {
  PFN_vkCreateCommandPool createPool{};
  PFN_vkDestroyCommandPool destroyPool{};
  PFN_vkAllocateCommandBuffers allocate{};
  PFN_vkResetCommandBuffer reset{};
  PFN_vkBeginCommandBuffer begin{};
  PFN_vkEndCommandBuffer end{};
  PFN_vkCmdBeginRenderPass beginPass{};
  PFN_vkCmdEndRenderPass endPass{};

  [[nodiscard]] bool Available() const noexcept;
};

struct SyncFunctions {
  PFN_vkCreateSemaphore createSemaphore{};
  PFN_vkDestroySemaphore destroySemaphore{};
  PFN_vkCreateFence createFence{};
  PFN_vkDestroyFence destroyFence{};
  PFN_vkWaitForFences waitFences{};
  PFN_vkResetFences resetFences{};
  PFN_vkQueueSubmit submit{};
  PFN_vkQueueWaitIdle waitIdle{};

  [[nodiscard]] bool Available() const noexcept;
};

struct DeviceFunctions {
  ImageFunctions images{};
  CommandFunctions commands{};
  SyncFunctions sync{};
  PFN_vkGetDeviceProcAddr resolve{};
};

class Device {
 public:
  [[nodiscard]] static std::expected<Device, std::error_code> Bind(
      const DeviceInfo& info);

  Device(const Device&) = delete;
  Device& operator=(const Device&) = delete;
  Device(Device&&) noexcept = default;
  Device& operator=(Device&&) = delete;
  ~Device() = default;

  [[nodiscard]] const DeviceInfo& Get() const noexcept;
  [[nodiscard]] const DeviceFunctions& Functions() const noexcept;
  [[nodiscard]] PFN_vkVoidFunction Function(const char* name) const noexcept;

 private:
  Device(Loader loader, DeviceInfo info, DeviceFunctions functions) noexcept;

  Loader loader_;
  const DeviceInfo kInfo_;
  const DeviceFunctions kFunctions_;
};

}  // namespace rgf::render::vulkan
