#pragma once

#if defined(__linux__) && defined(__x86_64__)

#include <dlfcn.h>
#include <sys/types.h>
#include <sys/user.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>

namespace rgf::remote {

[[nodiscard]] const void* FindSyscall(void* lib);
[[nodiscard]] const void* FindSyscallInLibc();
[[nodiscard]] const void* FindDlopenInLibc();
[[nodiscard]] const void* FindLibcBaseAddr(pid_t pid);
[[nodiscard]] std::optional<pid_t> FindPidByTid(pid_t tid);

enum class TraceOperation : std::uint8_t {
  Seize,
  Interrupt,
  Wait,
  Detach,
  ReadRegisters,
  WriteRegisters,
  ReadFpRegisters,
  WriteFpRegisters,
  ReadMemory,
  WriteMemory,
  Step,
  Continue,
  GetSignalInfo,
  SetSignalInfo,
  GetSignalMask,
  SetSignalMask,
  FindSyscall,
  Syscall,
  FindDlopen,
  Dlopen,
};

struct TraceError {
  TraceOperation operation;
  std::error_code code;
};

class TracedThread final {
 public:
  TracedThread(const TracedThread&) = delete;
  TracedThread& operator=(const TracedThread&) = delete;

  TracedThread(TracedThread&& other) noexcept;
  TracedThread& operator=(TracedThread&& other) noexcept;

  ~TracedThread();

  [[nodiscard]] static std::expected<TracedThread, TraceError> Attach(
      pid_t pid, pid_t tid);

  [[nodiscard]] pid_t Pid() const noexcept { return pid_; }
  [[nodiscard]] pid_t Tid() const noexcept { return tid_; }
  [[nodiscard]] explicit operator bool() const noexcept { return tid_ != 0; }

  [[nodiscard]] std::expected<void*, TraceError> Allocate(std::size_t size);
  [[nodiscard]] std::expected<void, TraceError> Deallocate(void* ptr,
                                                           std::size_t size);

  [[nodiscard]] std::expected<void, TraceError> ReadMemory(
      const void* remoteAddr, std::span<std::byte> buffer) const;
  [[nodiscard]] std::expected<void, TraceError> WriteMemory(
      void* remoteAddr, std::span<const std::byte> data) const;

  [[nodiscard]] std::expected<void*, TraceError> Dlopen(std::string_view path,
                                                        int flags = RTLD_NOW);

  [[nodiscard]] std::expected<void, TraceError> Step();

  [[nodiscard]] std::expected<user_regs_struct, TraceError> ReadRegisters()
      const;
  [[nodiscard]] std::expected<void, TraceError> WriteRegisters(
      const user_regs_struct& regs) const;

  [[nodiscard]] std::expected<void, TraceError> Detach();

 private:
  TracedThread(pid_t pid, pid_t tid) noexcept : pid_{pid}, tid_{tid} {}

  pid_t pid_{};
  pid_t tid_{};
  int sig_{};
};

}  // namespace rgf::remote

#endif
