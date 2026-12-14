#include <rgf/render/vulkan/error.hpp>
#include <string>

namespace rgf::render::vulkan {
namespace {

class ResultCategory final : public std::error_category {
 public:
  [[nodiscard]] const char* name() const noexcept override { return "Vulkan"; }

  [[nodiscard]] std::string message(int condition) const override {
    if (condition == VK_ERROR_OUT_OF_HOST_MEMORY) {
      return "VK_ERROR_OUT_OF_HOST_MEMORY";
    }
    if (condition == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
      return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    }
    if (condition == VK_ERROR_DEVICE_LOST) {
      return "VK_ERROR_DEVICE_LOST";
    }
    if (condition == VK_ERROR_INITIALIZATION_FAILED) {
      return "VK_ERROR_INITIALIZATION_FAILED";
    }
    if (condition == VK_ERROR_OUT_OF_DATE_KHR) {
      return "VK_ERROR_OUT_OF_DATE_KHR";
    }
    return "Vulkan result " + std::to_string(condition);
  }
};

}  // namespace

const std::error_category& ErrorCategory() noexcept {
  static const ResultCategory kCategory{};
  return kCategory;
}

std::expected<void, std::error_code> Check(VkResult result) noexcept {
  if (result != VK_SUCCESS) {
    return std::unexpected{
        std::error_code{static_cast<int>(result), ErrorCategory()}};
  }
  return {};
}

}  // namespace rgf::render::vulkan
