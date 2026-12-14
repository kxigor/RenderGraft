#pragma once

#include <expected>
#include <memory>
#include <optional>
#include <rgf/render/overlay.hpp>
#include <rgf/render/vulkan/frames.hpp>
#include <system_error>

namespace rgf::render::vulkan {

struct PresentFrame {
  SurfaceInfo surface{};
  std::uint32_t image{};
  std::span<const VkSemaphore> waits;
};

class Overlay {
 public:
  [[nodiscard]] static std::expected<Overlay, std::error_code> Bind(
      const DeviceInfo& device);

  Overlay(const Overlay&) = delete;
  Overlay& operator=(const Overlay&) = delete;
  Overlay(Overlay&&) noexcept;
  Overlay& operator=(Overlay&&) = delete;
  ~Overlay();

  [[nodiscard]] std::expected<std::optional<VkSemaphore>, std::error_code> Draw(
      const PresentFrame& frame, FrameCallback onInput, FrameCallback onFrame);
  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept;

 private:
  class Binding;

  explicit Overlay(std::unique_ptr<Binding> binding) noexcept;
  std::unique_ptr<Binding> binding_;
};

}  // namespace rgf::render::vulkan
