#pragma once

#include <atomic>

namespace rgf::integrations::talos {

struct Settings {
  std::atomic<bool> esp{true};
  std::atomic<bool> menu{false};
  std::atomic<bool> unload{false};
};

}  // namespace rgf::integrations::talos
