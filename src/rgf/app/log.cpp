#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#endif

#include <array>
#include <cerrno>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <rgf/app/log.hpp>
#include <system_error>

#ifdef _WIN32
#include <cwchar>
#include <rgf/win/scoped_handle.hpp>

#include "internal/self_module.hpp"
#else
#include <rgf/core/cast.hpp>
#include <string>
#endif

namespace rgf::app {

namespace {

constexpr std::size_t kMessageChars{256};

#ifdef _WIN32
constexpr std::size_t kSuffixChars{5};

void LogPlatform(const char* text) {
  OutputDebugStringA(text);

  const HMODULE kModule{SelfModule()};
  if (kModule == nullptr) {
    return;
  }

  std::array<WCHAR, MAX_PATH> path{};
  const DWORD kLength{GetModuleFileNameW(
      /*hModule    = */ kModule,
      /*lpFilename = */ path.data(),
      /*nSize      = */ static_cast<DWORD>(MAX_PATH))};
  if (kLength == 0 ||
      kLength + kSuffixChars > static_cast<std::size_t>(MAX_PATH)) {
    return;
  }
  std::wmemcpy(path.data() + kLength, L".log", kSuffixChars);

  const win::ScopedHandle kFile{CreateFileW(
      /*lpFileName            = */ path.data(),
      /*dwDesiredAccess       = */ FILE_APPEND_DATA,
      /*dwShareMode           = */ FILE_SHARE_READ | FILE_SHARE_WRITE,
      /*lpSecurityAttributes  = */ nullptr,
      /*dwCreationDisposition = */ OPEN_ALWAYS,
      /*dwFlagsAndAttributes  = */ FILE_ATTRIBUTE_NORMAL,
      /*hTemplateFile         = */ nullptr)};
  if (!kFile) {
    return;
  }

  DWORD written{};
  WriteFile(
      /*hFile                  = */ kFile.Get(),
      /*lpBuffer               = */ text,
      /*nNumberOfBytesToWrite  = */ static_cast<DWORD>(std::strlen(text)),
      /*lpNumberOfBytesWritten = */ &written,
      /*lpOverlapped           = */ nullptr);
}
#else
constexpr mode_t kLogFileMode{0644};

void WriteAll(int fileDescriptor, const char* data,
              std::size_t length) noexcept {
  std::size_t offset{0};
  while (offset < length) {
    const ssize_t kWritten{
        write(fileDescriptor, data + offset, length - offset)};
    if (kWritten == -1) {
      if (errno == EINTR) {
        continue;
      }
      return;
    }
    if (kWritten == 0) {
      return;
    }
    offset += static_cast<std::size_t>(kWritten);
  }
}

void LogPlatform(const char* text) {
  Dl_info info{};
  if (dladdr(core::PointerCast<const void*>(&Log), &info) == 0 ||
      info.dli_fname == nullptr || info.dli_fname[0] == '\0') {
    return;
  }
  const std::string kPath{std::string{info.dli_fname} + ".log"};
  const int kFile{open(kPath.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC,
                       kLogFileMode)};
  if (kFile < 0) {
    return;
  }
  WriteAll(kFile, text, std::strlen(text));
  close(kFile);
}
#endif

}  // namespace

void Log(const char* text) {
  if (text == nullptr) {
    return;
  }
  LogPlatform(text);
}

// NOLINTNEXTLINE(modernize-avoid-variadic-functions)
void Logf(const char* format, ...) {
  std::array<char, kMessageChars> message{};

  va_list arguments{};
  // NOLINTBEGIN(cppcoreguidelines-pro-bounds-array-to-pointer-decay)
  va_start(arguments, format);
  std::vsnprintf(message.data(), message.size(), format, arguments);
  va_end(arguments);
  // NOLINTEND(cppcoreguidelines-pro-bounds-array-to-pointer-decay)

  Log(message.data());
}

void LogFailure(const char* step, const std::error_code& error) {
  Logf("[rgf] %s failed: %s\n", step, error.message().c_str());
}

void LogInstalled(const char* what) { Logf("[rgf] hooked %s\n", what); }

}  // namespace rgf::app
