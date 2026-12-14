#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <rgf/win/scoped_handle.hpp>
#include <system_error>
#include <vector>

namespace rgf::hook::internal {

class PausedThreads {
 public:
  [[nodiscard]] static std::expected<PausedThreads, std::error_code> Acquire(
      std::uintptr_t entry, std::size_t patchSize) noexcept;

  PausedThreads(const PausedThreads&) = delete;
  PausedThreads& operator=(const PausedThreads&) = delete;
  PausedThreads(PausedThreads&& other) noexcept;
  PausedThreads& operator=(PausedThreads&&) = delete;
  ~PausedThreads();

 private:
  struct Thread {
    win::ScopedHandle handle;
    bool paused{};
  };

  PausedThreads() = default;

  [[nodiscard]] std::expected<void, std::error_code> Collect() noexcept;
  [[nodiscard]] std::expected<void, std::error_code> Pause() noexcept;
  [[nodiscard]] std::expected<void, std::error_code> Check(
      std::uintptr_t entry, std::size_t patchSize) const noexcept;

  std::vector<Thread> threads_;
};

}  // namespace rgf::hook::internal
