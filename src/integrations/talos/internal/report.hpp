#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace integrations::talos {

struct Settings;

namespace internal {

struct SessionStats {
  std::atomic<std::uint64_t> presented{0};
  std::atomic<std::uint64_t> rendered{0};
  std::atomic<std::uint64_t> captured{0};
  std::atomic<std::uint64_t> sampled{0};
  std::atomic<std::uintptr_t> world{0};
  std::atomic<std::uintptr_t> renderer{0};
  std::atomic<std::size_t> objects{0};
  std::atomic<std::size_t> markers{0};
};

void LogReport(const SessionStats& session, const Settings& settings);

}  // namespace internal

}  // namespace integrations::talos
