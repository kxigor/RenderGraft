#pragma once

#ifdef _WIN32

#include <windows.h>

#include <expected>
#include <rgf/win/remote_memory.hpp>
#include <system_error>

namespace rgf::remote {

inline constexpr DWORD kDefaultTimeoutMs{10000};

[[nodiscard]] std::expected<DWORD, std::error_code> FindProcessByImageName(
    PCWSTR imageName);

[[nodiscard]] std::expected<rgf::win::RemoteMemory, std::error_code> StrDupEx(
    HANDLE proc, PCWSTR text);

[[nodiscard]] std::expected<void, std::error_code> InjectLibrary(
    HANDLE proc, PCWSTR dllPath, DWORD timeoutMs = kDefaultTimeoutMs);

}  // namespace rgf::remote

#elif defined(__linux__) && defined(__x86_64__)

#include <sys/types.h>

#include <expected>
#include <filesystem>
#include <rgf/remote/process.hpp>
#include <string_view>
#include <system_error>

namespace rgf::remote {

[[nodiscard]] std::expected<pid_t, std::error_code> FindProcessByImageName(
    std::string_view imageName);

[[nodiscard]] std::expected<void*, TraceError> InjectLibrary(
    pid_t pid, const std::filesystem::path& libraryPath);

}  // namespace rgf::remote

#endif
