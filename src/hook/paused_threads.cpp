#include "paused_threads.hpp"

#include <tlhelp32.h>
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <limits>
#include <new>
#include <rgf/win/error.hpp>
#include <system_error>
#include <utility>

namespace rgf::hook::internal {

namespace {

constexpr DWORD kThreadAccess{THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                              THREAD_QUERY_LIMITED_INFORMATION | SYNCHRONIZE};
constexpr DWORD kCountError{std::numeric_limits<DWORD>::max()};

[[nodiscard]] bool Exited(HANDLE thread) noexcept {
  return WaitForSingleObject(thread, 0) == WAIT_OBJECT_0;
}

[[nodiscard]] std::expected<win::ScopedHandle, std::error_code> OpenPeer(
    DWORD threadId, DWORD processId) noexcept {
  win::ScopedHandle thread{OpenThread(kThreadAccess, FALSE, threadId)};
  if (!thread) {
    const auto kError{win::LastError()};
    if (kError.value() == ERROR_INVALID_PARAMETER) {
      return win::ScopedHandle{};
    }
    return std::unexpected{kError};
  }
  const DWORD kOwner{GetProcessIdOfThread(thread.Get())};
  if (kOwner == 0) {
    return std::unexpected{win::LastError()};
  }
  if (kOwner != processId) {
    return win::ScopedHandle{};
  }
  return thread;
}

[[nodiscard]] std::uintptr_t InstructionPointer(
    const CONTEXT& context) noexcept {
#if defined(_M_X64) || defined(__x86_64__)
  return context.Rip;
#elif defined(_M_IX86) || defined(__i386__)
  return context.Eip;
#else
  return context.Pc;
#endif
}

}  // namespace

std::expected<PausedThreads, std::error_code> PausedThreads::Acquire(
    std::uintptr_t entry, std::size_t patchSize) noexcept {
  PausedThreads paused;
  const auto kCollected{paused.Collect()};
  if (!kCollected) {
    return std::unexpected{kCollected.error()};
  }
  const auto kPaused{paused.Pause()};
  if (!kPaused) {
    return std::unexpected{kPaused.error()};
  }
  const auto kChecked{paused.Check(entry, patchSize)};
  if (!kChecked) {
    return std::unexpected{kChecked.error()};
  }
  return paused;
}

PausedThreads::PausedThreads(PausedThreads&& other) noexcept
    : threads_{std::exchange(other.threads_, {})} {}

PausedThreads::~PausedThreads() {
  bool failed{};
  for (const auto& thread : threads_) {
    if (thread.paused && ResumeThread(thread.handle.Get()) == kCountError &&
        !Exited(thread.handle.Get())) {
      failed = true;
    }
  }
  if (failed) {
    std::terminate();
  }
}

std::expected<void, std::error_code> PausedThreads::Collect() noexcept {
  const win::ScopedHandle kSnapshot{
      CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)};
  if (!kSnapshot) {
    return std::unexpected{win::LastError()};
  }
  THREADENTRY32 entry{};
  entry.dwSize = sizeof(entry);
  BOOL found{Thread32First(kSnapshot.Get(), &entry)};
  if (found == FALSE) {
    return std::unexpected{win::LastError()};
  }
  const auto kProcessId{GetCurrentProcessId()};
  const auto kThreadId{GetCurrentThreadId()};
  for (; found != FALSE; found = Thread32Next(kSnapshot.Get(), &entry)) {
    if (entry.th32OwnerProcessID == kProcessId &&
        entry.th32ThreadID != kThreadId) {
      auto thread{OpenPeer(entry.th32ThreadID, kProcessId)};
      if (!thread) {
        return std::unexpected{thread.error()};
      }
      if (*thread) {
        try {
          threads_.push_back(Thread{.handle = std::move(*thread)});
        } catch (const std::bad_alloc&) {
          return std::unexpected{
              std::make_error_code(std::errc::not_enough_memory)};
        }
      }
    }
    entry.dwSize = sizeof(entry);
  }
  const auto kError{win::LastError()};
  if (kError.value() != ERROR_NO_MORE_FILES) {
    return std::unexpected{kError};
  }
  return {};
}

std::expected<void, std::error_code> PausedThreads::Pause() noexcept {
  for (auto& thread : threads_) {
    if (SuspendThread(thread.handle.Get()) != kCountError) {
      thread.paused = true;
    } else {
      const auto kError{win::LastError()};
      if (!Exited(thread.handle.Get())) {
        return std::unexpected{kError};
      }
    }
  }
  return {};
}

std::expected<void, std::error_code> PausedThreads::Check(
    std::uintptr_t entry, std::size_t patchSize) const noexcept {
  for (const auto& thread : threads_) {
    if (!thread.paused) {
      continue;
    }
    CONTEXT context{};
    context.ContextFlags = CONTEXT_CONTROL;
    if (GetThreadContext(thread.handle.Get(), &context) == FALSE) {
      const auto kError{win::LastError()};
      if (Exited(thread.handle.Get())) {
        continue;
      }
      return std::unexpected{kError};
    }
    const auto kIp{InstructionPointer(context)};
    if (kIp > entry && kIp - entry < patchSize) {
      return std::unexpected{
          std::make_error_code(std::errc::device_or_resource_busy)};
    }
  }
  return {};
}

}  // namespace rgf::hook::internal
