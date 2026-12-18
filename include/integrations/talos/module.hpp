#pragma once

#include <cstdint>
#include <expected>
#include <rgf/hook/vtable.hpp>
#include <rgf/render/vulkan/presentation.hpp>
#include <system_error>

namespace integrations::talos {

class Module {
 public:
  [[nodiscard]] static std::expected<Module, std::error_code> Locate();

  [[nodiscard]] std::uintptr_t Base() const noexcept;
  [[nodiscard]] const rgf::render::vulkan::DeviceInfo& Device() const noexcept;
  [[nodiscard]] rgf::hook::Vtable PresentTable() const noexcept;
  [[nodiscard]] rgf::hook::Vtable DestroySwapchainTable() const noexcept;
  [[nodiscard]] std::expected<VkExtent2D, std::error_code> Extent()
      const noexcept;
  [[nodiscard]] std::expected<rgf::render::vulkan::PresentFrame,
                              std::error_code>
  Frame(const VkPresentInfoKHR& present) const noexcept;

 private:
  Module(std::uintptr_t base, rgf::render::vulkan::DeviceInfo device) noexcept;

  const std::uintptr_t kBase_;
  const rgf::render::vulkan::DeviceInfo kDevice_;
};

}  // namespace integrations::talos
