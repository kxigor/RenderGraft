#pragma once

#if defined(__linux__) && defined(__x86_64__)

#include <sys/types.h>

#include <cstdint>
#include <expected>
#include <rgf/remote/process.hpp>

#include "thread_state.hpp"

namespace rgf::remote::internal {

[[nodiscard]] std::expected<StopOutcome, TraceError> RunSyscallStepLoop(
    pid_t tid, std::uintptr_t syscallAddr, int savedSig);

}  // namespace rgf::remote::internal

#endif
