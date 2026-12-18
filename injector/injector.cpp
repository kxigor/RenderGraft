#include "injector.hpp"

#include <cstdio>
#include <expected>
#include <filesystem>
#include <rgf/remote/remote.hpp>
#include <system_error>

#ifdef _WIN32
#include <rgf/win/error.hpp>
#include <rgf/win/module_view.hpp>
#include <rgf/win/scoped_handle.hpp>
#else
#include <print>
#endif

namespace rgf::injector {
namespace {

#ifdef _WIN32
[[nodiscard]] std::expected<std::filesystem::path, std::error_code>
ResolveDllPath(PCWSTR dllName) {
  const auto kExecutable{win::ModuleView::Executable()};
  if (!kExecutable) {
    return std::unexpected{kExecutable.error()};
  }
  const auto kPath{kExecutable->Path()};
  if (!kPath) {
    return std::unexpected{kPath.error()};
  }
  return kPath->parent_path() / dllName;
}

int RunPlatform(const Target& target) {
  const std::expected<DWORD, std::error_code> kPid{
      remote::FindProcessByImageName(target.processImage)};
  if (!kPid) {
    std::fwprintf(stderr, L"[injector] target process not found: %ls (%hs)\n",
                  target.processImage, kPid.error().message().c_str());
    return 1;
  }

  constexpr DWORD kProcessAccess{
      PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
      PROCESS_VM_WRITE | PROCESS_VM_READ};
  const win::ScopedHandle kProc{OpenProcess(
      /*dwDesiredAccess = */ kProcessAccess,
      /*bInheritHandle  = */ FALSE,
      /*dwProcessId     = */ *kPid)};
  if (!kProc) {
    const std::error_code kError{win::LastError()};
    std::fwprintf(stderr, L"[injector] OpenProcess failed for pid %lu: %hs\n",
                  *kPid, kError.message().c_str());
    return 1;
  }

  const auto kDllPath{ResolveDllPath(target.dllName)};
  if (!kDllPath) {
    std::fwprintf(stderr, L"[injector] could not resolve the DLL path: %hs\n",
                  kDllPath.error().message().c_str());
    return 1;
  }

  const std::expected<void, std::error_code> kInjected{
      remote::InjectLibrary(kProc.Get(), kDllPath->c_str())};
  if (!kInjected) {
    std::fwprintf(stderr, L"[injector] injection failed: %hs\n",
                  kInjected.error().message().c_str());
    return 1;
  }

  std::wprintf(L"[injector] injected \"%ls\" into %ls (pid %lu)\n",
               kDllPath->c_str(), target.processImage, *kPid);
  return 0;
}
#else
[[nodiscard]] std::expected<std::filesystem::path, std::error_code>
ResolveLibraryPath(const char* libraryName) {
  std::error_code error;
  const auto kExe{std::filesystem::read_symlink("/proc/self/exe", error)};
  if (error) {
    return std::unexpected{error};
  }
  return kExe.parent_path() / libraryName;
}

int RunPlatform(const Target& target) {
  const auto kPid{remote::FindProcessByImageName(target.processImage)};
  if (!kPid) {
    std::println(stderr, "[injector] target process not found: {} ({})",
                 target.processImage, kPid.error().message());
    return 1;
  }

  const auto kLibraryPath{ResolveLibraryPath(target.libraryName)};
  if (!kLibraryPath) {
    std::println(stderr, "[injector] could not resolve library path: {}",
                 kLibraryPath.error().message());
    return 1;
  }

  const auto kInjected{remote::InjectLibrary(*kPid, *kLibraryPath)};
  if (!kInjected) {
    std::println(stderr, "[injector] injection failed (op={}): {}",
                 static_cast<unsigned>(kInjected.error().operation),
                 kInjected.error().code.message());
    return 1;
  }

  std::println("[injector] injected \"{}\" into {} (pid {}, handle={})",
               kLibraryPath->string(), target.processImage,
               static_cast<int>(*kPid), *kInjected);
  return 0;
}
#endif

}  // namespace

int Run(const Target& target) { return RunPlatform(target); }

}  // namespace rgf::injector
