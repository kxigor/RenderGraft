#pragma once

#include <cstdint>
#include <expected>
#include <rgf/hook/vtable.hpp>
#include <rgf/integrations/talos/internal/layout.hpp>
#include <rgf/render/vulkan/presentation.hpp>
#include <system_error>

namespace rgf::integrations::talos {

class Module {
 public:
  [[nodiscard]] static std::expected<Module, std::error_code> Locate();

  [[nodiscard]] std::uintptr_t Base() const noexcept;
  [[nodiscard]] const render::vulkan::DeviceInfo& Device() const noexcept;
  [[nodiscard]] hook::Vtable PresentTable() const noexcept;
  [[nodiscard]] hook::Vtable DestroySwapchainTable() const noexcept;
  [[nodiscard]] internal::Set2DProjectionFn Set2DProjection() const noexcept;
  [[nodiscard]] internal::InputMessageFn InputMessage() const noexcept;
  [[nodiscard]] std::expected<void, std::error_code> ClearInput()
      const noexcept;
  [[nodiscard]] std::expected<VkExtent2D, std::error_code> Extent()
      const noexcept;
  [[nodiscard]] std::expected<render::vulkan::PresentFrame, std::error_code>
  Frame(const VkPresentInfoKHR& present) const noexcept;

 private:
  Module(std::uintptr_t base, render::vulkan::DeviceInfo device) noexcept;

  const std::uintptr_t kBase_;
  const render::vulkan::DeviceInfo kDevice_;
};

}  // namespace rgf::integrations::talos
