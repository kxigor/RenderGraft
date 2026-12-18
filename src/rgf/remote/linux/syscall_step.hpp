#pragma once

#if defined(__linux__) && defined(__x86_64__)

#include <sys/types.h>
#include <sys/user.h>

#include <csignal>
#include <cstdint>
#include <expected>
#include <optional>
#include <rgf/remote/process.hpp>
#include <vector>

namespace rgf::remote::internal {

struct DeferredSignal {
  int sig{};
  siginfo_t info{};
};

struct StepOutcome {
  std::optional<user_regs_struct> afterRegs;
  std::optional<TraceError> error;
  std::vector<DeferredSignal> deferred;
  bool leftOriginalStop{false};
  bool atSignalDeliveryStop{false};
};

[[nodiscard]] std::expected<StepOutcome, TraceError> RunSyscallStepLoop(
    pid_t tid, std::uintptr_t syscallAddr, int savedSig);

}  // namespace rgf::remote::internal

#endif
