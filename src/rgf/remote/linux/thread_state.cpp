#if defined(__linux__) && defined(__x86_64__)

#include "thread_state.hpp"

#include <sys/syscall.h>
#include <unistd.h>

#include <csignal>
#include <expected>
#include <optional>
#include <ranges>
#include <tuple>
#include <utility>
#include <vector>

#include "ptrace.hpp"

namespace rgf::remote::internal {

namespace {

void RequeueSignal(pid_t pid, pid_t tid, int sig, const siginfo_t& info) {
  if (info.si_code < 0 && info.si_code != SI_TKILL) {
    siginfo_t copy{info};
    if (syscall(SYS_rt_tgsigqueueinfo, pid, tid, sig, &copy) == 0) {
      return;
    }
  }
  std::ignore = syscall(SYS_tgkill, pid, tid, sig);
}

[[nodiscard]] std::optional<TraceError> RestoreSignals(
    pid_t pid, pid_t tid, const SavedThreadState& saved,
    const StopOutcome& outcome, int& sigOut) {
  if (!outcome.atSignalDeliveryStop) {
    sigOut = 0;
    if (saved.sig != 0 && saved.siginfo.has_value()) {
      RequeueSignal(pid, tid, saved.sig, *saved.siginfo);
    }
    for (const auto& kDeferred : outcome.deferred) {
      RequeueSignal(pid, tid, kDeferred.sig, kDeferred.info);
    }
    return std::nullopt;
  }

  std::optional<TraceError> error;
  if (saved.sig != 0 && saved.siginfo.has_value()) {
    sigOut = saved.sig;
    if (outcome.leftOriginalStop) {
      if (const auto kStatus{WriteSignalInfo(tid, *saved.siginfo)}; !kStatus) {
        error = kStatus.error();
      }
    }
    for (const auto& kDeferred : outcome.deferred) {
      RequeueSignal(pid, tid, kDeferred.sig, kDeferred.info);
    }
    return error;
  }

  if (!outcome.deferred.empty()) {
    sigOut = outcome.deferred.front().sig;
    if (const auto kStatus{WriteSignalInfo(tid, outcome.deferred.front().info)};
        !kStatus) {
      error = kStatus.error();
    }
    for (const auto& kDeferred : outcome.deferred | std::views::drop(1)) {
      RequeueSignal(pid, tid, kDeferred.sig, kDeferred.info);
    }
    return error;
  }

  sigOut = 0;
  return std::nullopt;
}

}  // namespace

void RecordDeferred(std::vector<DeferredSignal>& deferred, int sig,
                    const siginfo_t& info) {
  for (const auto& kExisting : deferred) {
    if (kExisting.sig == sig) {
      return;
    }
  }
  deferred.push_back(DeferredSignal{.sig = sig, .info = info});
}

std::expected<SavedThreadState, TraceError> CaptureThreadState(pid_t tid,
                                                               int sig,
                                                               bool captureFp) {
  const auto kOldRegs{ReadRegs(tid)};
  if (!kOldRegs) {
    return std::unexpected{kOldRegs.error()};
  }

  std::optional<FpState> fpState;
  if (captureFp) {
    auto captured{ReadFpState(tid)};
    if (!captured) {
      return std::unexpected{captured.error()};
    }
    fpState = std::move(*captured);
  }

  const auto kOldMask{ReadSignalMask(tid)};
  if (!kOldMask) {
    return std::unexpected{kOldMask.error()};
  }

  SavedThreadState state{.regs = *kOldRegs,
                         .fpState = std::move(fpState),
                         .mask = *kOldMask,
                         .sig = sig,
                         .siginfo = std::nullopt};
  if (sig != 0) {
    const auto kInfo{ReadSignalInfo(tid)};
    if (!kInfo) {
      return std::unexpected{kInfo.error()};
    }
    state.siginfo = *kInfo;
  }

  return state;
}

std::optional<TraceError> RestoreThreadState(pid_t pid, pid_t tid,
                                             const SavedThreadState& saved,
                                             const StopOutcome& outcome,
                                             int& sigOut) {
  std::optional<TraceError> restoreError;
  if (const auto kStatus{WriteRegs(tid, saved.regs)}; !kStatus) {
    restoreError = kStatus.error();
  }
  if (saved.fpState.has_value()) {
    if (const auto kStatus{WriteFpState(tid, *saved.fpState)};
        !kStatus && !restoreError) {
      restoreError = kStatus.error();
    }
  }
  if (const auto kStatus{WriteSignalMask(tid, saved.mask)};
      !kStatus && !restoreError) {
    restoreError = kStatus.error();
  }
  if (const auto kSigError{RestoreSignals(pid, tid, saved, outcome, sigOut)};
      kSigError && !restoreError) {
    restoreError = *kSigError;
  }
  return restoreError;
}

}  // namespace rgf::remote::internal

#endif
