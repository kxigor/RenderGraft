#if defined(__linux__) && defined(__x86_64__)

#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <csignal>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <ranges>
#include <rgf/remote/process.hpp>
#include <system_error>
#include <tuple>

#include "procfs.hpp"
#include "ptrace.hpp"
#include "syscall_step.hpp"

namespace rgf::remote {

namespace {

constexpr std::intptr_t kMinKernelErrno{-4095};
constexpr std::uint64_t kInvalidOrigRax{~std::uint64_t{0}};
constexpr std::uint64_t kNoFd{~std::uint64_t{0}};
constexpr std::uint64_t kBlockedMaskExceptTrap{
    ~std::uint64_t{0} & ~(std::uint64_t{1} << (SIGTRAP - 1))};

struct SyscallArgs {
  std::uint64_t number{};
  std::uint64_t rdi{};
  std::uint64_t rsi{};
  std::uint64_t rdx{};
  std::uint64_t r10{};
  std::uint64_t r8{};
  std::uint64_t r9{};
};

struct SavedSyscallState {
  user_regs_struct regs{};
  std::uint64_t mask{};
  int sig{};
  std::optional<siginfo_t> siginfo;
};

[[nodiscard]] std::expected<SavedSyscallState, TraceError> CaptureSyscallState(
    pid_t tid, int sig) {
  const auto kOldRegs{internal::ReadRegs(tid)};
  if (!kOldRegs) {
    return std::unexpected{kOldRegs.error()};
  }

  const auto kOldMask{internal::ReadSignalMask(tid)};
  if (!kOldMask) {
    return std::unexpected{kOldMask.error()};
  }

  SavedSyscallState state{.regs = *kOldRegs,
                          .mask = *kOldMask,
                          .sig = sig,
                          .siginfo = std::nullopt};
  if (sig != 0) {
    const auto kInfo{internal::ReadSignalInfo(tid)};
    if (!kInfo) {
      return std::unexpected{kInfo.error()};
    }
    state.siginfo = *kInfo;
  }

  return state;
}

[[nodiscard]] user_regs_struct BuildSyscallRegs(const user_regs_struct& oldRegs,
                                                std::uintptr_t syscallAddr,
                                                const SyscallArgs& args) {
  user_regs_struct regs{oldRegs};
  regs.rip = syscallAddr;
  regs.orig_rax = kInvalidOrigRax;
  regs.rax = args.number;
  regs.rdi = args.rdi;
  regs.rsi = args.rsi;
  regs.rdx = args.rdx;
  regs.r10 = args.r10;
  regs.r8 = args.r8;
  regs.r9 = args.r9;
  return regs;
}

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
    pid_t pid, pid_t tid, const SavedSyscallState& saved,
    const internal::StepOutcome& outcome, int& sigOut) {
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
      if (const auto kStatus{internal::WriteSignalInfo(tid, *saved.siginfo)};
          !kStatus) {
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
    if (const auto kStatus{
            internal::WriteSignalInfo(tid, outcome.deferred.front().info)};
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

[[nodiscard]] std::expected<std::uintptr_t, TraceError> FinalizeSyscall(
    pid_t pid, pid_t tid, const SavedSyscallState& saved,
    const internal::StepOutcome& outcome, int& sigOut) {
  std::optional<TraceError> restoreError;
  if (const auto kStatus{internal::WriteRegs(tid, saved.regs)}; !kStatus) {
    restoreError = kStatus.error();
  }
  if (const auto kStatus{internal::WriteSignalMask(tid, saved.mask)};
      !kStatus && !restoreError) {
    restoreError = kStatus.error();
  }
  if (const auto kSigError{RestoreSignals(pid, tid, saved, outcome, sigOut)};
      kSigError && !restoreError) {
    restoreError = *kSigError;
  }

  if (outcome.error) {
    return std::unexpected{*outcome.error};
  }
  if (restoreError) {
    return std::unexpected{*restoreError};
  }
  if (!outcome.afterRegs.has_value()) {
    return internal::MakeError(TraceOperation::Step, std::errc::interrupted);
  }
  return static_cast<std::uintptr_t>(outcome.afterRegs->rax);
}

[[nodiscard]] std::expected<std::uintptr_t, TraceError> InvokeSyscall(
    pid_t& pid, pid_t& tid, int& sig, const SyscallArgs& args) {
  if (tid == 0) {
    return internal::MakeError(TraceOperation::Syscall,
                               std::errc::no_such_process);
  }

  const auto kSyscallAddr{internal::RemoteLibcAddr(pid, FindSyscallInLibc())};
  if (!kSyscallAddr) {
    return internal::MakeError(TraceOperation::FindSyscall,
                               std::errc::not_supported);
  }

  const auto kSaved{CaptureSyscallState(tid, sig)};
  if (!kSaved) {
    return std::unexpected{kSaved.error()};
  }

  // Block all blockable signals except SIGTRAP so asynchronous signals stay
  // queued in the kernel during the injected syscall. SIGTRAP must remain
  // unblocked, otherwise Linux's force_sig_fault() resets a custom SIGTRAP
  // handler to SIG_DFL when reporting the single-step trap.
  if (const auto kStatus{
          internal::WriteSignalMask(tid, kBlockedMaskExceptTrap)};
      !kStatus) {
    return std::unexpected{kStatus.error()};
  }

  const user_regs_struct kNewRegs{
      BuildSyscallRegs(kSaved->regs, *kSyscallAddr, args)};
  if (const auto kStatus{internal::WriteRegs(tid, kNewRegs)}; !kStatus) {
    std::ignore = internal::WriteSignalMask(tid, kSaved->mask);
    return std::unexpected{kStatus.error()};
  }

  const auto kOutcome{
      internal::RunSyscallStepLoop(tid, *kSyscallAddr, kSaved->sig)};
  if (!kOutcome) {
    if (kOutcome.error().code == std::errc::no_such_process) {
      pid = 0;
      tid = 0;
      sig = 0;
    }
    return std::unexpected{kOutcome.error()};
  }

  return FinalizeSyscall(pid, tid, *kSaved, *kOutcome, sig);
}

[[nodiscard]] std::expected<std::uintptr_t, TraceError> CheckSyscallResult(
    std::uintptr_t rawResult) {
  const auto kRaxVal{static_cast<std::intptr_t>(rawResult)};
  if (kRaxVal < 0 && kRaxVal >= kMinKernelErrno) {
    return std::unexpected{TraceError{
        .operation = TraceOperation::Syscall,
        .code = {static_cast<int>(-kRaxVal), std::generic_category()}}};
  }
  return rawResult;
}

}  // namespace

std::expected<void*, TraceError> TracedThread::Allocate(std::size_t size) {
  if (size == 0) {
    return internal::MakeError(TraceOperation::Syscall,
                               std::errc::invalid_argument);
  }

  const SyscallArgs kArgs{
      .number = SYS_mmap,
      .rdi = 0,
      .rsi = size,
      .rdx = static_cast<std::uint64_t>(PROT_READ | PROT_WRITE),
      .r10 = static_cast<std::uint64_t>(MAP_PRIVATE | MAP_ANONYMOUS),
      .r8 = kNoFd,
      .r9 = 0,
  };
  const auto kRaw{InvokeSyscall(pid_, tid_, sig_, kArgs)};
  if (!kRaw) {
    return std::unexpected{kRaw.error()};
  }

  const auto kChecked{CheckSyscallResult(*kRaw)};
  if (!kChecked) {
    return std::unexpected{kChecked.error()};
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<void*>(*kChecked);
}

std::expected<void, TraceError> TracedThread::Deallocate(void* ptr,
                                                         std::size_t size) {
  if (ptr == nullptr || size == 0) {
    return internal::MakeError(TraceOperation::Syscall,
                               std::errc::invalid_argument);
  }

  const SyscallArgs kArgs{
      .number = SYS_munmap,
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      .rdi = reinterpret_cast<std::uintptr_t>(ptr),
      .rsi = size,
      .rdx = 0,
      .r10 = 0,
      .r8 = 0,
      .r9 = 0,
  };
  const auto kRaw{InvokeSyscall(pid_, tid_, sig_, kArgs)};
  if (!kRaw) {
    return std::unexpected{kRaw.error()};
  }

  if (const auto kChecked{CheckSyscallResult(*kRaw)}; !kChecked) {
    return std::unexpected{kChecked.error()};
  }
  return {};
}

}  // namespace rgf::remote

#endif
