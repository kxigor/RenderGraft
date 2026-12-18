#pragma once

#if defined(__linux__) && defined(__x86_64__)

#include <array>
#include <cstdint>

namespace rgf::remote::internal {

inline constexpr std::array<std::uint8_t, 2> kSyscallBytes{0x0F, 0x05};

}  // namespace rgf::remote::internal

#endif
