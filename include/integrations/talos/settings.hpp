#pragma once

#include <atomic>

namespace integrations::talos {

struct Settings {
  std::atomic<bool> esp{true};
  std::atomic<bool> menu{false};
  std::atomic<bool> unload{false};
};

}  // namespace integrations::talos
