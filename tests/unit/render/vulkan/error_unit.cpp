#include <gtest/gtest.h>

#include <rgf/render/vulkan/error.hpp>

namespace {

TEST(VulkanResult, AcceptsSuccess) {
  EXPECT_TRUE(rgf::render::vulkan::Check(VK_SUCCESS));
}

TEST(VulkanResult, PreservesTheResultCodeAndCategory) {
  const auto kResult{rgf::render::vulkan::Check(VK_ERROR_OUT_OF_DATE_KHR)};
  ASSERT_FALSE(kResult);
  EXPECT_EQ(kResult.error().value(), VK_ERROR_OUT_OF_DATE_KHR);
  EXPECT_EQ(kResult.error().category(), rgf::render::vulkan::ErrorCategory());
  EXPECT_EQ(kResult.error().message(), "VK_ERROR_OUT_OF_DATE_KHR");
}

}  // namespace
