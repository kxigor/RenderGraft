#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <span>

namespace rgf::render::vulkan {

struct DeviceInfo {
  VkInstance instance{VK_NULL_HANDLE};
  VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
  VkDevice device{VK_NULL_HANDLE};
  VkQueue queue{VK_NULL_HANDLE};
  std::uint32_t queueFamily{};
};

struct SurfaceInfo {
  VkSwapchainKHR swapchain{VK_NULL_HANDLE};
  VkFormat format{VK_FORMAT_UNDEFINED};
  VkExtent2D extent{};
  std::uint32_t minimumImages{};
};

struct PresentFrame {
  SurfaceInfo surface{};
  std::uint32_t image{};
  std::span<const VkSemaphore> waits;
};

}  // namespace rgf::render::vulkan
