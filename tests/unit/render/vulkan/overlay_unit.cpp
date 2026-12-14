#include <gtest/gtest.h>

#include <rgf/render/vulkan/overlay.hpp>
#include <system_error>

namespace {

TEST(VulkanOverlay, RejectsAnEmptyDeviceBeforeLoadingTheDriver) {
  const auto kOverlay{rgf::render::vulkan::Overlay::Bind({})};
  ASSERT_FALSE(kOverlay);
  EXPECT_EQ(kOverlay.error(), std::errc::invalid_argument);
}

}  // namespace
