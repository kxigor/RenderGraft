#if defined(__linux__) && defined(__x86_64__)

#include <sys/ptrace.h>
#include <sys/wait.h>

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <rgf/remote/error.hpp>
#include <rgf/remote/process.hpp>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>

#include "memory.hpp"
#include "procfs.hpp"
#include "ptrace.hpp"
#include "thread_state.hpp"

namespace rgf::remote {

namespace {

constexpr std::uint64_t kInvalidOrigRax{~std::uint64_t{0}};
constexpr std::uint64_t kRedZoneSize{128};
constexpr std::uint64_t kStackAlignment{16};
constexpr std::uint64_t kReturnAddrSize{sizeof(std::uint64_t)};
constexpr std::uint64_t kMinStackMargin{kRedZoneSize + kStackAlignment +
                                        kReturnAddrSize};
constexpr std::uint64_t kReturnTrapAddr{0};
constexpr std::uint64_t kTrapFlag{0x100};
constexpr std::uint64_t kDirectionFlag{0x400};
constexpr int kMaxCallInterrupts{16};

constexpr std::uint64_t SignalBit(int sig) {
  return std::uint64_t{1} << (sig - 1);
}

// Keep synchronous fault signals unblocked so Linux's force_sig_fault() does
// not reset custom target handlers (e.g. for SIGSEGV) to SIG_DFL.
constexpr std::uint64_t kBlockedMaskForCall{
    ~std::uint64_t{0} &
    ~(SignalBit(SIGSEGV) | SignalBit(SIGTRAP) | SignalBit(SIGILL) |
      SignalBit(SIGFPE) | SignalBit(SIGBUS))};

enum class LoopAction : std::uint8_t {
  Continue,
  Break,
};

struct DlopenTarget {
  std::uintptr_t dlopenAddr{};
  std::uintptr_t remotePath{};
  int flags{};
};

[[nodiscard]] user_regs_struct BuildCallRegs(const user_regs_struct& oldRegs,
                                             const DlopenTarget& target,
                                             std::uint64_t callSp) {
  user_regs_struct regs{oldRegs};
  regs.rip = target.dlopenAddr;
  regs.rsp = callSp;
  regs.orig_rax = kInvalidOrigRax;
  regs.rdi = target.remotePath;
  regs.rsi =
      static_cast<std::uint64_t>(static_cast<std::uint32_t>(target.flags));
  regs.eflags &= ~(kTrapFlag | kDirectionFlag);
  return regs;
}

[[nodiscard]] LoopAction HandleCallSignalStop(pid_t tid, int waitStatus,
                                              std::uint64_t expectedReturnRsp,
                                              bool canRetry,
                                              internal::StopOutcome& outcome) {
  outcome.atSignalDeliveryStop = true;
  const int kStopSignal{WSTOPSIG(waitStatus)};
  const auto kRegs{internal::ReadRegs(tid)};
  if (!kRegs) {
    outcome.error = kRegs.error();
    return LoopAction::Break;
  }

  if (kStopSignal == SIGSEGV && kRegs->rip == kReturnTrapAddr &&
      kRegs->rsp == expectedReturnRsp) {
    outcome.afterRegs = *kRegs;
    return LoopAction::Break;
  }

  if (kStopSignal == SIGSTOP || kStopSignal == SIGTRAP) {
    const auto kInfo{internal::ReadSignalInfo(tid)};
    if (!kInfo) {
      outcome.error = kInfo.error();
      return LoopAction::Break;
    }
    if (kStopSignal == SIGSTOP || kInfo->si_code <= 0) {
      internal::RecordDeferred(outcome.deferred, kStopSignal, *kInfo);
      if (canRetry) {
        return LoopAction::Continue;
      }
    }
  }

  outcome.error = TraceError{
      .operation = TraceOperation::Dlopen,
      .code = std::make_error_code(std::errc::interrupted),
  };
  return LoopAction::Break;
}

[[nodiscard]] std::expected<internal::StopOutcome, TraceError> RunCallLoop(
    pid_t tid, std::uint64_t expectedReturnRsp, int savedSig) {
  internal::StopOutcome outcome;
  outcome.atSignalDeliveryStop = (savedSig != 0);

  for (int attempt{0}; attempt <= kMaxCallInterrupts; ++attempt) {
    if (ptrace(PTRACE_CONT, tid, nullptr, nullptr) == -1) {
      const int kErr{errno};
      const TraceError kError{.operation = TraceOperation::Continue,
                              .code = {kErr, std::generic_category()}};
      if (kErr == ESRCH) {
        return std::unexpected{kError};
      }
      outcome.error = kError;
      break;
    }
    outcome.leftOriginalStop = true;

    const auto kWaitStatus{internal::WaitForStop(tid)};
    if (!kWaitStatus) {
      auto error{kWaitStatus.error()};
      if (error.code == std::errc::no_such_process) {
        error.operation = TraceOperation::Continue;
      }
      return std::unexpected{error};
    }

    const bool kCanRetry{attempt < kMaxCallInterrupts};
    if (internal::WaitEvent(*kWaitStatus) != 0) {
      outcome.atSignalDeliveryStop = false;
      if (internal::WaitEvent(*kWaitStatus) == PTRACE_EVENT_STOP && kCanRetry) {
        continue;
      }
      outcome.error = TraceError{
          .operation = TraceOperation::Dlopen,
          .code = std::make_error_code(std::errc::interrupted),
      };
      break;
    }

    if (HandleCallSignalStop(tid, *kWaitStatus, expectedReturnRsp, kCanRetry,
                             outcome) == LoopAction::Break) {
      break;
    }
  }

  return outcome;
}

[[nodiscard]] std::expected<void*, TraceError> FinalizeCall(
    pid_t pid, pid_t tid, const internal::SavedThreadState& saved,
    const internal::StopOutcome& outcome, int& sigOut) {
  const auto kRestoreError{
      internal::RestoreThreadState(pid, tid, saved, outcome, sigOut)};

  if (outcome.error) {
    return std::unexpected{*outcome.error};
  }
  if (kRestoreError) {
    return std::unexpected{*kRestoreError};
  }
  if (!outcome.afterRegs.has_value()) {
    return internal::MakeError(TraceOperation::Dlopen, std::errc::interrupted);
  }
  if (outcome.afterRegs->rax == 0) {
    return std::unexpected{
        TraceError{.operation = TraceOperation::Dlopen,
                   .code = make_error_code(Error::LoadLibraryFailed)}};
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<void*>(outcome.afterRegs->rax);
}

[[nodiscard]] std::expected<void*, TraceError> InvokeDlopen(
    pid_t& pid, pid_t& tid, int& sig, const DlopenTarget& target) {
  const auto kSaved{internal::CaptureThreadState(tid, sig, true)};
  if (!kSaved) {
    return std::unexpected{kSaved.error()};
  }

  if (kSaved->regs.rsp < kMinStackMargin) {
    return internal::MakeError(TraceOperation::Dlopen, std::errc::bad_address);
  }
  const std::uint64_t kAlignedSp{(kSaved->regs.rsp - kRedZoneSize) &
                                 ~(kStackAlignment - 1)};
  const std::uint64_t kCallSp{kAlignedSp - kReturnAddrSize};

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  auto* const kReturnSlot{reinterpret_cast<void*>(kCallSp)};
  if (const auto kWrite{internal::WriteRemoteMemory(
          pid, kReturnSlot, std::as_bytes(std::span{&kReturnTrapAddr, 1}))};
      !kWrite) {
    return std::unexpected{kWrite.error()};
  }

  if (const auto kStatus{internal::WriteSignalMask(tid, kBlockedMaskForCall)};
      !kStatus) {
    return std::unexpected{kStatus.error()};
  }

  const user_regs_struct kNewRegs{BuildCallRegs(kSaved->regs, target, kCallSp)};
  if (const auto kStatus{internal::WriteRegs(tid, kNewRegs)}; !kStatus) {
    std::ignore = internal::WriteSignalMask(tid, kSaved->mask);
    return std::unexpected{kStatus.error()};
  }

  const auto kOutcome{RunCallLoop(tid, kAlignedSp, kSaved->sig)};
  if (!kOutcome) {
    if (kOutcome.error().code == std::errc::no_such_process) {
      pid = 0;
      tid = 0;
      sig = 0;
    }
    return std::unexpected{kOutcome.error()};
  }

  return FinalizeCall(pid, tid, *kSaved, *kOutcome, sig);
}

}  // namespace

std::expected<void*, TraceError> TracedThread::Dlopen(std::string_view path,
                                                      int flags) {
  if (tid_ == 0) {
    return internal::MakeError(TraceOperation::Dlopen,
                               std::errc::no_such_process);
  }
  if (path.empty() || path.contains('\0')) {
    return internal::MakeError(TraceOperation::Dlopen,
                               std::errc::invalid_argument);
  }

  const auto kDlopenAddr{internal::RemoteLibcAddr(pid_, FindDlopenInLibc())};
  if (!kDlopenAddr) {
    return internal::MakeError(TraceOperation::FindDlopen,
                               std::errc::not_supported);
  }

  const std::string kNulPath{path};
  const std::size_t kPathSize{kNulPath.size() + 1};
  const auto kRemotePath{Allocate(kPathSize)};
  if (!kRemotePath) {
    return std::unexpected{kRemotePath.error()};
  }

  const auto kPathBytes{std::as_bytes(std::span{kNulPath.c_str(), kPathSize})};
  if (const auto kWrite{WriteMemory(*kRemotePath, kPathBytes)}; !kWrite) {
    if (tid_ != 0) {
      std::ignore = Deallocate(*kRemotePath, kPathSize);
    }
    return std::unexpected{kWrite.error()};
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto kRemotePathAddr{reinterpret_cast<std::uintptr_t>(*kRemotePath)};
  const auto kHandle{InvokeDlopen(pid_, tid_, sig_,
                                  DlopenTarget{.dlopenAddr = *kDlopenAddr,
                                               .remotePath = kRemotePathAddr,
                                               .flags = flags})};
  if (!kHandle) {
    if (tid_ != 0) {
      std::ignore = Deallocate(*kRemotePath, kPathSize);
    }
    return std::unexpected{kHandle.error()};
  }

  if (const auto kDealloc{Deallocate(*kRemotePath, kPathSize)}; !kDealloc) {
    return std::unexpected{kDealloc.error()};
  }
  return *kHandle;
}

}  // namespace rgf::remote

#endif
