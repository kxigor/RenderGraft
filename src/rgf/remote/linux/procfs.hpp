#pragma once

#if defined(__linux__) && defined(__x86_64__)

#include <sys/types.h>

#include <cstdint>
#include <optional>

namespace rgf::remote::internal {

[[nodiscard]] std::optional<std::uintptr_t> RemoteLibcAddr(
    pid_t pid, const void* localAddr);

}  // namespace rgf::remote::internal

#endif
