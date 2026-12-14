#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <expected>
#include <memory>
#include <rgf/render/vulkan/device.hpp>
#include <span>
#include <system_error>

namespace rgf::render::vulkan {

struct SurfaceInfo {
  VkSwapchainKHR swapchain{VK_NULL_HANDLE};
  VkFormat format{VK_FORMAT_UNDEFINED};
  VkExtent2D extent{};
  std::uint32_t minimumImages{};
};

class Frames {
 public:
  [[nodiscard]] static std::expected<Frames, std::error_code> Create(
      const Device& device, SurfaceInfo surface);

  Frames(const Frames&) = delete;
  Frames& operator=(const Frames&) = delete;
  Frames(Frames&&) noexcept;
  Frames& operator=(Frames&&) = delete;
  ~Frames();

  [[nodiscard]] VkRenderPass Get() const noexcept;
  [[nodiscard]] std::uint32_t Count() const noexcept;
  [[nodiscard]] std::expected<VkCommandBuffer, std::error_code> Begin(
      std::uint32_t image);
  [[nodiscard]] std::expected<VkSemaphore, std::error_code> Submit(
      std::uint32_t image, std::span<const VkSemaphore> waits);
  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept;

 private:
  class Binding;

  explicit Frames(std::unique_ptr<Binding> binding) noexcept;
  std::unique_ptr<Binding> binding_;
};

}  // namespace rgf::render::vulkan
