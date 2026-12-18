#include <atomic>
#include <cstdio>
#include <rgf/module/entry.hpp>
#include <thread>

namespace rgf::module {

namespace {

[[nodiscard]] std::atomic<bool>& Started() noexcept {
  static std::atomic<bool> started{false};
  return started;
}

void RunModule(AttachCallback onAttach) noexcept {
  try {
    onAttach();
  } catch (...) {
    // NOLINTNEXTLINE(cert-err33-c)
    std::fputs("[rgf] module callback failed\n", stderr);
  }
}

}  // namespace

bool StartModule(AttachCallback onAttach) noexcept {
  if (onAttach == nullptr) {
    return false;
  }
  if (Started().exchange(true)) {
    return false;
  }
  try {
    std::thread{&RunModule, onAttach}.detach();
    return true;
  } catch (...) {
    Started().store(false);
    return false;
  }
}

}  // namespace rgf::module
