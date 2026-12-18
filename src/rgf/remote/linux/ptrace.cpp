#if defined(__linux__) && defined(__x86_64__)

#include "ptrace.hpp"

#include <elf.h>
#include <sys/ptrace.h>
#include <sys/uio.h>
#include <sys/user.h>
#include <sys/wait.h>

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <system_error>
#include <utility>
#include <vector>

namespace rgf::remote::internal {

namespace {

constexpr unsigned kWaitEventShift{16};
constexpr std::size_t kInitialXstateSize{4096};
constexpr std::size_t kMaxXstateSize{65536};

[[nodiscard]] void* RegsetAsPtr(std::uintptr_t regset) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<void*>(regset);
}

[[nodiscard]] std::expected<FpState, TraceError> ReadLegacyFpState(pid_t tid) {
  std::vector<std::byte> buffer(sizeof(user_fpregs_struct));
  iovec iov{.iov_base = buffer.data(), .iov_len = buffer.size()};
  if (ptrace(PTRACE_GETREGSET, tid, RegsetAsPtr(NT_FPREGSET), &iov) == -1) {
    return SystemError(TraceOperation::ReadFpRegisters);
  }
  buffer.resize(iov.iov_len);
  return FpState{.regset = NT_FPREGSET, .data = std::move(buffer)};
}

}  // namespace

std::unexpected<TraceError> SystemError(TraceOperation operation) {
  return std::unexpected{TraceError{.operation = operation,
                                    .code = {errno, std::generic_category()}}};
}

std::unexpected<TraceError> MakeError(TraceOperation operation,
                                      std::errc code) {
  return std::unexpected{
      TraceError{.operation = operation, .code = std::make_error_code(code)}};
}

unsigned WaitEvent(int waitStatus) {
  return static_cast<unsigned>(waitStatus) >> kWaitEventShift;
}

std::expected<int, TraceError> WaitForStop(pid_t tid) {
  int waitStatus{};
  while (waitpid(tid, &waitStatus, __WALL) == -1) {
    if (errno != EINTR) {
      return SystemError(TraceOperation::Wait);
    }
  }

  if (!WIFSTOPPED(waitStatus)) {
    return MakeError(TraceOperation::Wait, std::errc::no_such_process);
  }

  return waitStatus;
}

std::expected<user_regs_struct, TraceError> ReadRegs(pid_t tid) {
  user_regs_struct regs{};
  if (ptrace(PTRACE_GETREGS, tid, nullptr, &regs) == -1) {
    return SystemError(TraceOperation::ReadRegisters);
  }
  return regs;
}

std::expected<void, TraceError> WriteRegs(pid_t tid,
                                          const user_regs_struct& regs) {
  if (ptrace(PTRACE_SETREGS, tid, nullptr, &regs) == -1) {
    return SystemError(TraceOperation::WriteRegisters);
  }
  return {};
}

std::expected<FpState, TraceError> ReadFpState(pid_t tid) {
  for (std::size_t size{kInitialXstateSize}; size <= kMaxXstateSize;
       size *= 2) {
    std::vector<std::byte> buffer(size);
    iovec iov{.iov_base = buffer.data(), .iov_len = buffer.size()};
    if (ptrace(PTRACE_GETREGSET, tid, RegsetAsPtr(NT_X86_XSTATE), &iov) == 0) {
      if (iov.iov_len < buffer.size() || size == kMaxXstateSize) {
        buffer.resize(iov.iov_len);
        return FpState{.regset = NT_X86_XSTATE, .data = std::move(buffer)};
      }
      continue;
    }
    if (errno == ENODEV) {
      return ReadLegacyFpState(tid);
    }
    return SystemError(TraceOperation::ReadFpRegisters);
  }
  return MakeError(TraceOperation::ReadFpRegisters, std::errc::not_supported);
}

std::expected<void, TraceError> WriteFpState(pid_t tid, const FpState& state) {
  iovec iov{
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
      .iov_base = const_cast<std::byte*>(state.data.data()),
      .iov_len = state.data.size(),
  };
  if (ptrace(PTRACE_SETREGSET, tid, RegsetAsPtr(state.regset), &iov) == -1) {
    return SystemError(TraceOperation::WriteFpRegisters);
  }
  return {};
}

std::expected<std::uint64_t, TraceError> ReadSignalMask(pid_t tid) {
  std::uint64_t mask{};
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  const void* const kSizeArg{reinterpret_cast<const void*>(sizeof(mask))};
  if (ptrace(PTRACE_GETSIGMASK, tid, kSizeArg, &mask) == -1) {
    return SystemError(TraceOperation::GetSignalMask);
  }
  return mask;
}

std::expected<void, TraceError> WriteSignalMask(pid_t tid, std::uint64_t mask) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  const void* const kSizeArg{reinterpret_cast<const void*>(sizeof(mask))};
  if (ptrace(PTRACE_SETSIGMASK, tid, kSizeArg, &mask) == -1) {
    return SystemError(TraceOperation::SetSignalMask);
  }
  return {};
}

std::expected<siginfo_t, TraceError> ReadSignalInfo(pid_t tid) {
  siginfo_t info{};
  if (ptrace(PTRACE_GETSIGINFO, tid, nullptr, &info) == -1) {
    return SystemError(TraceOperation::GetSignalInfo);
  }
  return info;
}

std::expected<void, TraceError> WriteSignalInfo(pid_t tid,
                                                const siginfo_t& info) {
  if (ptrace(PTRACE_SETSIGINFO, tid, nullptr, &info) == -1) {
    return SystemError(TraceOperation::SetSignalInfo);
  }
  return {};
}

}  // namespace rgf::remote::internal

#endif
