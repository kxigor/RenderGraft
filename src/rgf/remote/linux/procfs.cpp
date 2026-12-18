#if defined(__linux__) && defined(__x86_64__)

#include "procfs.hpp"

#include <unistd.h>

#include <charconv>
#include <cstdint>
#include <fstream>
#include <ios>
#include <optional>
#include <rgf/remote/process.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace rgf::remote {

namespace {

struct LibcMapping {
  std::uintptr_t base{};
  std::string device;
  std::uint64_t inode{};
};

[[nodiscard]] bool IsLibcPath(std::string_view path) {
  constexpr std::string_view kDeletedSuffix{" (deleted)"};
  if (path.ends_with(kDeletedSuffix)) {
    path.remove_suffix(kDeletedSuffix.size());
  }
  const auto kSlash{path.rfind('/')};
  if (kSlash == std::string_view::npos) {
    return false;
  }
  const std::string_view kName{path.substr(kSlash + 1)};
  return kName == "libc.so.6" ||
         (kName.starts_with("libc-") && kName.ends_with(".so"));
}

[[nodiscard]] std::optional<LibcMapping> FindLibcMapping(pid_t pid) {
  if (pid <= 0) {
    return std::nullopt;
  }

  std::ifstream maps{"/proc/" + std::to_string(pid) + "/maps"};
  if (!maps.is_open()) {
    return std::nullopt;
  }

  std::string line;
  while (std::getline(maps, line)) {
    if (const auto kLastNonSpace{line.find_last_not_of(" \t\r\n")};
        kLastNonSpace != std::string::npos) {
      line.erase(kLastNonSpace + 1);
    }

    std::istringstream fields{line};
    std::uintptr_t start{};
    std::uintptr_t end{};
    std::uintptr_t offset{};
    std::uint64_t inode{};
    std::string permissions;
    std::string device;
    char dash{};

    if (!(fields >> std::hex >> start >> dash >> end >> permissions >> offset >>
          device >> std::dec >> inode) ||
        dash != '-' || offset != 0) {
      continue;
    }

    std::string path;
    if (!std::getline(fields >> std::ws, path) || !IsLibcPath(path)) {
      continue;
    }

    return LibcMapping{
        .base = start, .device = std::move(device), .inode = inode};
  }

  return std::nullopt;
}

}  // namespace

std::optional<std::uintptr_t> internal::RemoteLibcAddr(pid_t pid,
                                                       const void* localAddr) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto kLocal{reinterpret_cast<std::uintptr_t>(localAddr)};
  if (kLocal == 0) {
    return std::nullopt;
  }

  const auto kRemoteMapping{FindLibcMapping(pid)};
  const auto kLocalMapping{FindLibcMapping(getpid())};
  if (!kRemoteMapping || !kLocalMapping || kLocal < kLocalMapping->base) {
    return std::nullopt;
  }

  // Ensure both processes map the exact same libc binary on disk (guards
  // against 32-bit/64-bit mismatches or foreign container libc images).
  if (kLocalMapping->inode != 0 &&
      (kRemoteMapping->device != kLocalMapping->device ||
       kRemoteMapping->inode != kLocalMapping->inode)) {
    return std::nullopt;
  }

  return kRemoteMapping->base + (kLocal - kLocalMapping->base);
}

const void* FindLibcBaseAddr(pid_t pid) {
  const auto kMapping{FindLibcMapping(pid)};
  if (!kMapping) {
    return nullptr;
  }
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<const void*>(kMapping->base);
}

std::optional<pid_t> FindPidByTid(pid_t tid) {
  if (tid <= 0) {
    return std::nullopt;
  }
  constexpr std::string_view kPrefix{"Tgid:"};
  std::ifstream status{"/proc/" + std::to_string(tid) + "/status"};

  std::string line;
  while (std::getline(status, line)) {
    if (!line.starts_with(kPrefix)) {
      continue;
    }

    const auto kPos{line.find_first_not_of(" \t", kPrefix.size())};
    if (kPos == std::string::npos) {
      return std::nullopt;
    }

    pid_t tgid{};
    const auto* const kEnd{line.data() + line.size()};
    const auto [ptr, ec]{std::from_chars(line.data() + kPos, kEnd, tgid)};
    if (ec != std::errc{} || ptr != kEnd || tgid <= 0) {
      return std::nullopt;
    }
    return tgid;
  }

  return std::nullopt;
}

}  // namespace rgf::remote

#endif
