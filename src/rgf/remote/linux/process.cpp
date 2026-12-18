#if defined(__linux__) && defined(__x86_64__)

#include <sys/ptrace.h>
#include <sys/wait.h>

#include <cerrno>
#include <csignal>
#include <cstdint>
#include <expected>
#include <rgf/remote/process.hpp>
#include <system_error>
#include <tuple>
#include <utility>

#include "ptrace.hpp"

namespace rgf::remote {

namespace {

[[nodiscard]] void* SignalAsPtr(int sig) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<void*>(static_cast<std::intptr_t>(sig));
}

[[nodiscard]] std::expected<void, TraceError> ClassifyStepStop(
    pid_t tid, int waitStatus, bool steppedWithSignal, int& sigOut) {
  const auto kInterrupted{
      internal::MakeError(TraceOperation::Step, std::errc::interrupted)};
  if (internal::WaitEvent(waitStatus) != 0) {
    return kInterrupted;
  }

  const int kStopSignal{WSTOPSIG(waitStatus)};
  if (kStopSignal != SIGTRAP) {
    sigOut = kStopSignal;
    return kInterrupted;
  }

  const auto kInfo{internal::ReadSignalInfo(tid)};
  if (!kInfo) {
    return std::unexpected{kInfo.error()};
  }

  // On x86 Linux a single-stepped system call can report TRAP_BRKPT.
  if (kInfo->si_code == TRAP_TRACE || kInfo->si_code == TRAP_BRKPT) {
    return {};
  }

  // Linux uses ptrace_notify(SIGTRAP, 0) at signal handler entry.
  if (steppedWithSignal && kInfo->si_code == SIGTRAP) {
    return kInterrupted;
  }

  sigOut = SIGTRAP;
  return kInterrupted;
}

}  // namespace

TracedThread::TracedThread(TracedThread&& other) noexcept
    : pid_{std::exchange(other.pid_, 0)},
      tid_{std::exchange(other.tid_, 0)},
      sig_{std::exchange(other.sig_, 0)} {}

TracedThread& TracedThread::operator=(TracedThread&& other) noexcept {
  if (this != &other) {
    std::ignore = Detach();
    pid_ = std::exchange(other.pid_, 0);
    tid_ = std::exchange(other.tid_, 0);
    sig_ = std::exchange(other.sig_, 0);
  }
  return *this;
}

TracedThread::~TracedThread() { std::ignore = Detach(); }

std::expected<TracedThread, TraceError> TracedThread::Attach(pid_t pid,
                                                             pid_t tid) {
  if (ptrace(PTRACE_SEIZE, tid, nullptr, nullptr) == -1) {
    return internal::SystemError(TraceOperation::Seize);
  }

  TracedThread thread{pid, tid};
  if (ptrace(PTRACE_INTERRUPT, tid, nullptr, nullptr) == -1) {
    const int kErr{errno};
    if (kErr == ESRCH) {
      thread.pid_ = 0;
      thread.tid_ = 0;
    }
    return std::unexpected{TraceError{.operation = TraceOperation::Interrupt,
                                      .code = {kErr, std::generic_category()}}};
  }

  const auto kWaitStatus{internal::WaitForStop(tid)};
  if (!kWaitStatus) {
    if (kWaitStatus.error().code == std::errc::no_such_process) {
      thread.pid_ = 0;
      thread.tid_ = 0;
    }
    return std::unexpected{kWaitStatus.error()};
  }
  if (internal::WaitEvent(*kWaitStatus) == 0) {
    thread.sig_ = WSTOPSIG(*kWaitStatus);
  }
  return thread;
}

std::expected<void, TraceError> TracedThread::Step() {
  if (tid_ == 0) {
    return internal::MakeError(TraceOperation::Step,
                               std::errc::no_such_process);
  }
  if (ptrace(PTRACE_SINGLESTEP, tid_, nullptr, SignalAsPtr(sig_)) == -1) {
    const int kErr{errno};
    if (kErr == ESRCH) {
      pid_ = 0;
      tid_ = 0;
      sig_ = 0;
    }
    return std::unexpected{TraceError{.operation = TraceOperation::Step,
                                      .code = {kErr, std::generic_category()}}};
  }

  const bool kSteppedWithSignal{sig_ != 0};
  sig_ = 0;

  const auto kWaitStatus{internal::WaitForStop(tid_)};
  if (!kWaitStatus) {
    auto error{kWaitStatus.error()};
    if (error.code == std::errc::no_such_process) {
      error.operation = TraceOperation::Step;
      pid_ = 0;
      tid_ = 0;
    }
    return std::unexpected{error};
  }

  return ClassifyStepStop(tid_, *kWaitStatus, kSteppedWithSignal, sig_);
}

std::expected<user_regs_struct, TraceError> TracedThread::ReadRegisters()
    const {
  if (tid_ == 0) {
    return internal::MakeError(TraceOperation::ReadRegisters,
                               std::errc::no_such_process);
  }
  return internal::ReadRegs(tid_);
}

std::expected<void, TraceError> TracedThread::WriteRegisters(
    const user_regs_struct& regs) const {
  if (tid_ == 0) {
    return internal::MakeError(TraceOperation::WriteRegisters,
                               std::errc::no_such_process);
  }
  return internal::WriteRegs(tid_, regs);
}

std::expected<void, TraceError> TracedThread::Detach() {
  if (tid_ == 0) {
    return {};
  }
  if (ptrace(PTRACE_DETACH, tid_, nullptr, SignalAsPtr(sig_)) == -1) {
    return internal::SystemError(TraceOperation::Detach);
  }
  pid_ = 0;
  tid_ = 0;
  sig_ = 0;
  return {};
}

}  // namespace rgf::remote

#endif
