#include <link.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <limits>
#include <optional>
#include <rgf/process/error.hpp>
#include <rgf/process/memory.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace rgf::process {

namespace {

struct Region {
  std::uintptr_t begin{};
  std::uintptr_t end{};
};

struct Mapping {
  std::uintptr_t begin{};
  std::uintptr_t end{};
  bool readable{};
  bool writable{};
};

constexpr std::size_t kCacheSlots{64};

[[nodiscard]] std::array<Region, kCacheSlots>& Cache() noexcept {
  thread_local std::array<Region, kCacheSlots> cache{};
  return cache;
}

[[nodiscard]] std::size_t& NextSlot() noexcept {
  thread_local std::size_t slot{0};
  return slot;
}

[[nodiscard]] RegionStats& Stats() noexcept {
  thread_local RegionStats stats{};
  return stats;
}

[[nodiscard]] bool CoveredByCache(std::uintptr_t begin,
                                  std::uintptr_t end) noexcept {
  return std::ranges::any_of(Cache(), [begin, end](const Region& region) {
    return begin >= region.begin && end <= region.end;
  });
}

void Remember(std::uintptr_t begin, std::uintptr_t end) noexcept {
  Cache().at(NextSlot()) = Region{.begin = begin, .end = end};
  NextSlot() = (NextSlot() + 1) % kCacheSlots;
}

[[nodiscard]] std::optional<Mapping> QueryMapping(std::uintptr_t begin,
                                                  std::uintptr_t end) noexcept {
  try {
    std::ifstream maps{"/proc/self/maps"};
    std::string line;
    while (std::getline(maps, line)) {
      std::istringstream fields{line};
      std::uintptr_t start{};
      std::uintptr_t finish{};
      std::string perms;
      char dash{};
      if (!(fields >> std::hex >> start >> dash >> finish >> perms) ||
          dash != '-') {
        continue;
      }
      if (begin >= start && end <= finish) {
        return Mapping{.begin = start,
                       .end = finish,
                       .readable = perms.contains('r'),
                       .writable = perms.contains('w')};
      }
    }
  } catch (...) {
    return std::nullopt;
  }
  return std::nullopt;
}

struct ModuleQuery {
  std::string_view wanted;
  std::optional<std::uintptr_t> base;
};

[[nodiscard]] bool MatchesModule(const char* imageName,
                                 std::string_view wanted) noexcept {
  const std::string_view kPath{imageName != nullptr ? imageName : ""};
  if (wanted.empty()) {
    return kPath.empty();
  }
  if (kPath == wanted) {
    return true;
  }
  const auto kSlash{kPath.rfind('/')};
  return kSlash != std::string_view::npos && kPath.substr(kSlash + 1) == wanted;
}

[[nodiscard]] int FindModuleCallback(dl_phdr_info* info, std::size_t /*size*/,
                                     void* data) noexcept {
  auto& query{*static_cast<ModuleQuery*>(data)};
  if (!MatchesModule(info->dlpi_name, query.wanted)) {
    return 0;
  }

  std::uintptr_t minVaddr{std::numeric_limits<std::uintptr_t>::max()};
  for (std::size_t i{0}; i < info->dlpi_phnum; ++i) {
    const auto& kHeader{info->dlpi_phdr[i]};
    if (kHeader.p_type == PT_LOAD) {
      minVaddr =
          std::min(minVaddr, static_cast<std::uintptr_t>(kHeader.p_vaddr));
    }
  }
  if (minVaddr == std::numeric_limits<std::uintptr_t>::max()) {
    minVaddr = 0;
  }
  query.base = static_cast<std::uintptr_t>(info->dlpi_addr) + minVaddr;
  return 1;
}

}  // namespace

void ForgetReadableRegions() noexcept {
  Cache().fill(Region{});
  NextSlot() = 0;
}

RegionStats ReadableRegionStats() noexcept { return Stats(); }

void ForgetRegionStats() noexcept { Stats() = RegionStats{}; }

std::expected<std::uintptr_t, std::error_code> ModuleBase(
    const char* name) noexcept {
  ModuleQuery query{
      .wanted = name != nullptr ? std::string_view{name} : std::string_view{},
      .base = std::nullopt};
  dl_iterate_phdr(&FindModuleCallback, &query);
  if (!query.base) {
    return std::unexpected{make_error_code(Error::ModuleNotFound)};
  }
  return *query.base;
}

bool IsWritable(const void* address, std::size_t size) noexcept {
  if (address == nullptr || size == 0) {
    return false;
  }

  const std::uintptr_t kBegin{std::bit_cast<std::uintptr_t>(address)};
  const std::uintptr_t kEnd{kBegin + size};
  if (kEnd < kBegin) {
    return false;
  }

  const auto kMapping{QueryMapping(kBegin, kEnd)};
  return kMapping.has_value() && kMapping->writable;
}

bool IsReadable(const void* address, std::size_t size) noexcept {
  if (address == nullptr || size == 0) {
    return false;
  }

  const std::uintptr_t kBegin{std::bit_cast<std::uintptr_t>(address)};
  const std::uintptr_t kEnd{kBegin + size};
  if (kEnd < kBegin) {
    return false;
  }
  if (CoveredByCache(kBegin, kEnd)) {
    ++Stats().hits;
    return true;
  }

  ++Stats().queries;

  const auto kMapping{QueryMapping(kBegin, kEnd)};
  if (!kMapping || !kMapping->readable) {
    return false;
  }

  Remember(kMapping->begin, kMapping->end);
  return true;
}

}  // namespace rgf::process
