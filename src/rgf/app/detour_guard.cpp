#include <atomic>
#include <chrono>
#include <rgf/app/detour_guard.hpp>
#include <thread>

namespace rgf::app {

namespace {

constexpr std::chrono::milliseconds kDrainPoll{10};
constexpr int kDrainTicks{200};
constexpr std::chrono::milliseconds kSettle{100};

[[nodiscard]] std::atomic<int>& DetourDepth() noexcept {
  static std::atomic<int> depth{0};
  return depth;
}

}  // namespace

DetourGuard::DetourGuard() noexcept { DetourDepth().fetch_add(1); }

DetourGuard::~DetourGuard() { DetourDepth().fetch_sub(1); }

void WaitForDetours() noexcept {
  for (int tick{0}; tick < kDrainTicks; ++tick) {
    if (DetourDepth().load() == 0) {
      break;
    }
    std::this_thread::sleep_for(kDrainPoll);
  }

  std::this_thread::sleep_for(kSettle);
}

}  // namespace rgf::app
