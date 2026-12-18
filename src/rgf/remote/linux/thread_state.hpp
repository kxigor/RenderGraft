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

#include "ptrace.hpp"

namespace rgf::remote::internal {

struct DeferredSignal {
  int sig{};
  siginfo_t info{};
};

struct StopOutcome {
  std::optional<user_regs_struct> afterRegs;
  std::optional<TraceError> error;
  std::vector<DeferredSignal> deferred;
  bool leftOriginalStop{false};
  bool atSignalDeliveryStop{false};
};

struct SavedThreadState {
  user_regs_struct regs{};
  std::optional<FpState> fpState;
  std::uint64_t mask{};
  int sig{};
  std::optional<siginfo_t> siginfo;
};

void RecordDeferred(std::vector<DeferredSignal>& deferred, int sig,
                    const siginfo_t& info);

[[nodiscard]] std::expected<SavedThreadState, TraceError> CaptureThreadState(
    pid_t tid, int sig, bool captureFp);

[[nodiscard]] std::optional<TraceError> RestoreThreadState(
    pid_t pid, pid_t tid, const SavedThreadState& saved,
    const StopOutcome& outcome, int& sigOut);

}  // namespace rgf::remote::internal

#endif
