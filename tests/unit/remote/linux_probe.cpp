#include <unistd.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <tuple>

namespace {

[[gnu::constructor]] void OnLoad() {
  // Deliberately clobber XMM registers so tests verify FP/SIMD restoration.
  const std::array<std::uint64_t, 2> kClobber{0xDEADBEEFCAFEBABEULL,
                                              0x0123456789ABCDEFULL};
  asm volatile("movdqu %0, %%xmm0\n\tmovdqu %0, %%xmm1"
               :
               : "m"(kClobber)
               : "xmm0", "xmm1");

  const char* const kFdEnv{std::getenv("RGF_PROBE_FD")};
  if (kFdEnv == nullptr || kFdEnv[0] == '\0') {
    return;
  }

  char* end{nullptr};
  const long kFd{std::strtol(kFdEnv, &end, 10)};
  if (end != kFdEnv && *end == '\0' && kFd >= 0) {
    constexpr std::array<char, 2> kMarker{'o', 'k'};
    std::ignore = write(static_cast<int>(kFd), kMarker.data(), kMarker.size());
  }
}

}  // namespace
