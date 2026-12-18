#pragma once

#if defined(__linux__) && defined(__x86_64__)

#include <sys/types.h>

#include <cstddef>
#include <expected>
#include <rgf/remote/process.hpp>
#include <span>

namespace rgf::remote::internal {

[[nodiscard]] std::expected<void, TraceError> WriteRemoteMemory(
    pid_t pid, void* remoteAddr, std::span<const std::byte> data);

}  // namespace rgf::remote::internal

#endif
