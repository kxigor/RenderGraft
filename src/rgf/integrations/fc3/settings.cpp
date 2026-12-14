#include <rgf/integrations/fc3/settings.hpp>

namespace rgf::config {

Settings& Current() noexcept {
  static Settings settings{};
  return settings;
}

}  // namespace rgf::config
