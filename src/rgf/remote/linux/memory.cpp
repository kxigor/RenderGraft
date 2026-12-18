#if defined(__linux__) && defined(__x86_64__)

#include "memory.hpp"

#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <rgf/remote/process.hpp>
#include <span>
#include <system_error>
#include <tuple>

#include "procfs.hpp"
#include "ptrace.hpp"
#include "syscall_step.hpp"
#include "thread_state.hpp"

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

[[nodiscard]] std::expected<std::uintptr_t, TraceError> FinalizeSyscall(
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

  const auto kSaved{internal::CaptureThreadState(tid, sig, false)};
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

std::expected<void, TraceError> internal::WriteRemoteMemory(
    pid_t pid, void* remoteAddr, std::span<const std::byte> data) {
  std::size_t offset{0};
  while (offset < data.size()) {
    const std::size_t kRemaining{data.size() - offset};
    const iovec kLocal{
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
        .iov_base = const_cast<std::byte*>(data.data() + offset),
        .iov_len = kRemaining,
    };
    const iovec kRemote{
        .iov_base = static_cast<std::byte*>(remoteAddr) + offset,
        .iov_len = kRemaining,
    };
    const ssize_t kTransferred{
        process_vm_writev(pid, &kLocal, 1, &kRemote, 1, 0)};
    if (kTransferred == -1) {
      if (errno == EINTR) {
        continue;
      }
      return SystemError(TraceOperation::WriteMemory);
    }
    if (kTransferred == 0) {
      return MakeError(TraceOperation::WriteMemory, std::errc::bad_address);
    }
    offset += static_cast<std::size_t>(kTransferred);
  }
  return {};
}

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

std::expected<void, TraceError> TracedThread::ReadMemory(
    const void* remoteAddr, std::span<std::byte> buffer) const {
  if (tid_ == 0) {
    return internal::MakeError(TraceOperation::ReadMemory,
                               std::errc::no_such_process);
  }

  std::size_t offset{0};
  while (offset < buffer.size()) {
    const std::size_t kRemaining{buffer.size() - offset};
    const iovec kLocal{.iov_base = buffer.data() + offset,
                       .iov_len = kRemaining};
    const auto* const kRemoteByte{static_cast<const std::byte*>(remoteAddr) +
                                  offset};
    const iovec kRemote{
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
        .iov_base = const_cast<std::byte*>(kRemoteByte),
        .iov_len = kRemaining,
    };
    const ssize_t kTransferred{
        process_vm_readv(pid_, &kLocal, 1, &kRemote, 1, 0)};
    if (kTransferred == -1) {
      if (errno == EINTR) {
        continue;
      }
      return internal::SystemError(TraceOperation::ReadMemory);
    }
    if (kTransferred == 0) {
      return internal::MakeError(TraceOperation::ReadMemory,
                                 std::errc::bad_address);
    }
    offset += static_cast<std::size_t>(kTransferred);
  }
  return {};
}

std::expected<void, TraceError> TracedThread::WriteMemory(
    void* remoteAddr, std::span<const std::byte> data) const {
  if (tid_ == 0) {
    return internal::MakeError(TraceOperation::WriteMemory,
                               std::errc::no_such_process);
  }
  return internal::WriteRemoteMemory(pid_, remoteAddr, data);
}

}  // namespace rgf::remote

#endif
