#include <gtest/gtest.h>

#include <integrations/fc3/settings.hpp>

TEST(ConfigUnit, StartsWithTheEspOnAndNothingPending) {
  const integrations::fc3::settings::Settings kDefaults{};

  EXPECT_TRUE(kDefaults.espEnabled);
  EXPECT_TRUE(kDefaults.menuVisible);
  EXPECT_FALSE(kDefaults.unloadRequested);
}

TEST(ConfigUnit, HandsOutOneSharedInstance) {
  integrations::fc3::settings::Settings& settings{
      integrations::fc3::settings::Current()};
  const bool kWas{settings.espEnabled.load()};

  settings.espEnabled.store(!kWas);
  EXPECT_EQ(integrations::fc3::settings::Current().espEnabled.load(), !kWas);

  settings.espEnabled.store(kWas);
  EXPECT_EQ(integrations::fc3::settings::Current().espEnabled.load(), kWas);
}

// The engine's update thread reads this toggle while the render thread writes
// it from the menu, so a plain bool would be a data race by the standard even
// where the hardware never tears it.
TEST(ConfigUnit, TheEspToggleIsSafeToShareBetweenThreads) {
  EXPECT_TRUE(integrations::fc3::settings::Current().espEnabled.is_lock_free());
}
