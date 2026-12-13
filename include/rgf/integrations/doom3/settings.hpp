#pragma once

#include <atomic>

namespace rgf::integrations::doom3 {

inline constexpr float kDefaultAimCone{60.0F};
inline constexpr float kMinimumAimCone{10.0F};
inline constexpr float kMaximumAimCone{180.0F};

struct Settings {
  std::atomic<bool> aim{true};
  std::atomic<bool> esp{true};
  std::atomic<bool> menu{false};
  std::atomic<bool> unload{false};
  std::atomic<float> aimCone{kDefaultAimCone};
};

}  // namespace rgf::integrations::doom3
