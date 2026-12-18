#if defined(__linux__) && defined(__x86_64__)

#include "syscall_step.hpp"

#include <sys/ptrace.h>
#include <sys/wait.h>

#include <cerrno>
#include <csignal>
#include <cstdint>
#include <expected>
#include <system_error>
#include <vector>

#include "ptrace.hpp"
#include "syscall_instruction.hpp"

namespace rgf::remote::internal {

namespace {

constexpr int kMaxSyscallInterrupts{16};

enum class LoopAction : std::uint8_t {
  Continue,
  Break,
};

void RecordDeferred(std::vector<DeferredSignal>& deferred, int sig,
                    const siginfo_t& info) {
  for (const auto& kExisting : deferred) {
    if (kExisting.sig == sig) {
      return;
    }
  }
  deferred.push_back(DeferredSignal{.sig = sig, .info = info});
}

[[nodiscard]] LoopAction HandleEventStop(pid_t tid, int waitStatus,
                                         std::uintptr_t syscallAddr,
                                         bool canRetry, StepOutcome& outcome) {
  outcome.atSignalDeliveryStop = false;
  const unsigned kEvent{WaitEvent(waitStatus)};
  const int kStopSignal{WSTOPSIG(waitStatus)};
  const auto kRegs{ReadRegs(tid)};
  if (!kRegs) {
    outcome.error = kRegs.error();
    return LoopAction::Break;
  }

  if (kEvent == PTRACE_EVENT_STOP && kStopSignal == SIGTRAP &&
      kRegs->rip == syscallAddr && canRetry) {
    // Leftover PTRACE_INTERRUPT stop (e.g. queued when a signal raced with
    // PTRACE_INTERRUPT during Attach()); resume so the syscall executes.
    return LoopAction::Continue;
  }

  if (kRegs->rip == syscallAddr + kSyscallBytes.size()) {
    outcome.afterRegs = *kRegs;
  } else {
    outcome.error =
        TraceError{.operation = TraceOperation::Step,
                   .code = std::make_error_code(std::errc::interrupted)};
  }
  return LoopAction::Break;
}

[[nodiscard]] LoopAction HandleSignalStop(pid_t tid, int waitStatus,
                                          std::uintptr_t syscallAddr,
                                          bool canRetry, StepOutcome& outcome) {
  outcome.atSignalDeliveryStop = true;
  const int kStopSignal{WSTOPSIG(waitStatus)};
  const auto kInfo{ReadSignalInfo(tid)};
  if (!kInfo) {
    outcome.error = kInfo.error();
    return LoopAction::Break;
  }

  const auto kRegs{ReadRegs(tid)};
  if (!kRegs) {
    outcome.error = kRegs.error();
    return LoopAction::Break;
  }

  if (kStopSignal == SIGTRAP &&
      (kInfo->si_code == TRAP_TRACE || kInfo->si_code == TRAP_BRKPT) &&
      kRegs->rip == syscallAddr + kSyscallBytes.size()) {
    outcome.afterRegs = *kRegs;
    return LoopAction::Break;
  }

  if (kStopSignal == SIGTRAP || kStopSignal == SIGSTOP) {
    RecordDeferred(outcome.deferred, kStopSignal, *kInfo);
    if (kRegs->rip == syscallAddr + kSyscallBytes.size()) {
      outcome.afterRegs = *kRegs;
      return LoopAction::Break;
    }
    if (kRegs->rip == syscallAddr && canRetry) {
      return LoopAction::Continue;
    }
  }

  outcome.error =
      TraceError{.operation = TraceOperation::Step,
                 .code = std::make_error_code(std::errc::interrupted)};
  return LoopAction::Break;
}

}  // namespace

std::expected<StepOutcome, TraceError> RunSyscallStepLoop(
    pid_t tid, std::uintptr_t syscallAddr, int savedSig) {
  StepOutcome outcome;
  outcome.atSignalDeliveryStop = (savedSig != 0);

  for (int attempt{0}; attempt <= kMaxSyscallInterrupts; ++attempt) {
    if (ptrace(PTRACE_SINGLESTEP, tid, nullptr, nullptr) == -1) {
      const int kErr{errno};
      const TraceError kError{.operation = TraceOperation::Step,
                              .code = {kErr, std::generic_category()}};
      if (kErr == ESRCH) {
        return std::unexpected{kError};
      }
      outcome.error = kError;
      break;
    }
    outcome.leftOriginalStop = true;

    const auto kWaitStatus{WaitForStop(tid)};
    if (!kWaitStatus) {
      auto error{kWaitStatus.error()};
      if (error.code == std::errc::no_such_process) {
        error.operation = TraceOperation::Step;
      }
      return std::unexpected{error};
    }

    const bool kCanRetry{attempt < kMaxSyscallInterrupts};
    const LoopAction kAction{
        WaitEvent(*kWaitStatus) != 0
            ? HandleEventStop(tid, *kWaitStatus, syscallAddr, kCanRetry,
                              outcome)
            : HandleSignalStop(tid, *kWaitStatus, syscallAddr, kCanRetry,
                               outcome)};
    if (kAction == LoopAction::Break) {
      break;
    }
  }

  return outcome;
}

}  // namespace rgf::remote::internal

#endif
