#pragma once

#include <cstdint>
#include <expected>
#ifdef _WIN32
#include <integrations/talos/internal/layout.hpp>
#endif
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
#ifdef _WIN32
  [[nodiscard]] internal::Set2DProjectionFn Set2DProjection() const noexcept;
  [[nodiscard]] internal::InputMessageFn InputMessage() const noexcept;
  [[nodiscard]] std::expected<void, std::error_code> ClearInput()
      const noexcept;
#endif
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
