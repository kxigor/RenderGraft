#include <gtest/gtest.h>

#include <rgf/integrations/doom3/module.hpp>
#include <system_error>

namespace {

TEST(Doom3Module, RejectsAnUnsupportedExecutableBeforeInstallingHooks) {
  const auto kModule{rgf::integrations::doom3::Module::Locate()};
  ASSERT_FALSE(kModule.has_value());
  EXPECT_EQ(kModule.error(), std::make_error_code(std::errc::not_supported));
}

}  // namespace
