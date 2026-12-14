#include <integrations/fc3/settings.hpp>

namespace integrations::fc3::settings {

Settings& Current() noexcept {
  static Settings settings{};
  return settings;
}

}  // namespace integrations::fc3::settings
