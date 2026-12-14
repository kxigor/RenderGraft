#pragma once

#include <vulkan/vulkan.h>

#include <expected>
#include <system_error>

namespace rgf::render::vulkan {

[[nodiscard]] const std::error_category& ErrorCategory() noexcept;
[[nodiscard]] std::expected<void, std::error_code> Check(
    VkResult result) noexcept;

}  // namespace rgf::render::vulkan
