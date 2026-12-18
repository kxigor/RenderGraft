#pragma once

#if defined(__linux__) && defined(__x86_64__)

#include <sys/types.h>
#include <sys/user.h>

#include <csignal>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <rgf/remote/process.hpp>
#include <system_error>
#include <vector>

namespace rgf::remote::internal {

[[nodiscard]] std::unexpected<TraceError> SystemError(TraceOperation operation);
[[nodiscard]] std::unexpected<TraceError> MakeError(TraceOperation operation,
                                                    std::errc code);

[[nodiscard]] unsigned WaitEvent(int waitStatus);
[[nodiscard]] std::expected<int, TraceError> WaitForStop(pid_t tid);

[[nodiscard]] std::expected<user_regs_struct, TraceError> ReadRegs(pid_t tid);
[[nodiscard]] std::expected<void, TraceError> WriteRegs(
    pid_t tid, const user_regs_struct& regs);

struct FpState {
  std::uintptr_t regset{};
  std::vector<std::byte> data;
};

[[nodiscard]] std::expected<FpState, TraceError> ReadFpState(pid_t tid);
[[nodiscard]] std::expected<void, TraceError> WriteFpState(
    pid_t tid, const FpState& state);

[[nodiscard]] std::expected<std::uint64_t, TraceError> ReadSignalMask(
    pid_t tid);
[[nodiscard]] std::expected<void, TraceError> WriteSignalMask(
    pid_t tid, std::uint64_t mask);
[[nodiscard]] std::expected<siginfo_t, TraceError> ReadSignalInfo(pid_t tid);
[[nodiscard]] std::expected<void, TraceError> WriteSignalInfo(
    pid_t tid, const siginfo_t& info);

}  // namespace rgf::remote::internal

#endif
