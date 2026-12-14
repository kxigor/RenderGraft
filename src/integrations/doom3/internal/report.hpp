#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace integrations::doom3 {

struct FrameStats;
struct Settings;

namespace internal {

struct SessionStats {
  std::atomic<std::uint64_t> frames{0};
  std::atomic<std::uint64_t> corrections{0};
  std::atomic<std::uint64_t> rendered{0};
  std::atomic<std::size_t> entities{0};
  std::atomic<std::size_t> boxes{0};
};

void LogReport(const SessionStats& session, const FrameStats& frame,
               const Settings& settings);

}  // namespace internal

}  // namespace integrations::doom3
