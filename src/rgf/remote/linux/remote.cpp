#if defined(__linux__) && defined(__x86_64__)

#include <unistd.h>

#include <charconv>
#include <expected>
#include <filesystem>
#include <fstream>
#include <optional>
#include <rgf/remote/process.hpp>
#include <rgf/remote/remote.hpp>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>

namespace rgf::remote {

namespace {

[[nodiscard]] std::optional<pid_t> ParsePid(std::string_view name) noexcept {
  if (name.empty()) {
    return std::nullopt;
  }
  pid_t pid{};
  const auto [ptr, error]{std::from_chars(name.begin(), name.end(), pid)};
  if (error != std::errc{} || ptr != name.end() || pid <= 0) {
    return std::nullopt;
  }
  return pid;
}

[[nodiscard]] bool MatchesProcess(const std::filesystem::path& procDir,
                                  std::string_view imageName) {
  std::ifstream comm{procDir / "comm"};
  std::string commName;
  if (std::getline(comm, commName)) {
    if (!commName.empty() && commName.back() == '\r') {
      commName.pop_back();
    }
    if (commName == imageName) {
      return true;
    }
  }

  std::error_code error;
  const auto kExe{std::filesystem::read_symlink(procDir / "exe", error)};
  if (error) {
    return false;
  }
  return kExe.filename().string() == imageName;
}

}  // namespace

std::expected<pid_t, std::error_code> FindProcessByImageName(
    std::string_view imageName) {
  if (imageName.empty()) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }

  const pid_t kSelf{getpid()};
  std::error_code error;
  const std::filesystem::directory_iterator kEntries{"/proc", error};
  if (error) {
    return std::unexpected{error};
  }

  for (const auto& entry : kEntries) {
    const std::string kName{entry.path().filename().string()};
    const auto kPid{ParsePid(kName)};
    if (!kPid || *kPid == kSelf) {
      continue;
    }
    if (MatchesProcess(entry.path(), imageName)) {
      return *kPid;
    }
  }

  return std::unexpected{std::make_error_code(std::errc::no_such_process)};
}

std::expected<void*, TraceError> InjectLibrary(
    pid_t pid, const std::filesystem::path& libraryPath) {
  if (pid <= 0) {
    return std::unexpected{
        TraceError{.operation = TraceOperation::Seize,
                   .code = std::make_error_code(std::errc::invalid_argument)}};
  }

  std::error_code error;
  const auto kCanonical{std::filesystem::canonical(libraryPath, error)};
  if (error) {
    return std::unexpected{
        TraceError{.operation = TraceOperation::Dlopen, .code = error}};
  }

  auto thread{TracedThread::Attach(pid, pid)};
  if (!thread) {
    return std::unexpected{thread.error()};
  }

  const auto kHandle{thread->Dlopen(kCanonical.string())};
  if (!kHandle) {
    std::ignore = thread->Detach();
    return std::unexpected{kHandle.error()};
  }

  if (const auto kDetached{thread->Detach()}; !kDetached) {
    return std::unexpected{kDetached.error()};
  }
  return *kHandle;
}

}  // namespace rgf::remote

#endif
