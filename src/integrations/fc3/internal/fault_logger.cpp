#include "fault_logger.hpp"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <rgf/app/log.hpp>
#include <rgf/core/cast.hpp>
#include <tuple>

namespace integrations::fc3::session {

namespace {

constexpr DWORD kWriteFlag{1};

[[nodiscard]] LPTOP_LEVEL_EXCEPTION_FILTER& PreviousFilter() noexcept {
  static LPTOP_LEVEL_EXCEPTION_FILTER previous{nullptr};
  return previous;
}

void LogOrigin(const void* address) {
  std::array<WCHAR, MAX_PATH> path{};
  HMODULE module{nullptr};

  if (GetModuleHandleExW(
          /*dwFlags      = */ GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
          /*lpModuleName = */ static_cast<PCWSTR>(address),
          /*phModule     = */ &module) == FALSE ||
      GetModuleFileNameW(
          /*hModule    = */ module,
          /*lpFilename = */ path.data(),
          /*nSize      = */ static_cast<DWORD>(MAX_PATH)) == 0) {
    rgf::app::Log("[rgf] fault in no known module\n");
    return;
  }

  const std::uintptr_t kBase{rgf::core::PointerCast<std::uintptr_t>(module)};
  const std::uintptr_t kOffset{rgf::core::PointerCast<std::uintptr_t>(address) -
                               kBase};
  rgf::app::Logf("[rgf] fault in %ls + %llX\n", path.data(),
                 static_cast<std::uint64_t>(kOffset));
}

void LogAccess(const EXCEPTION_RECORD& record) {
  if (record.ExceptionCode != EXCEPTION_ACCESS_VIOLATION ||
      record.NumberParameters < 2) {
    return;
  }

  rgf::app::Logf(
      "[rgf] %s at %llX\n",
      record.ExceptionInformation[0] == kWriteFlag ? "writing" : "reading",
      static_cast<std::uint64_t>(record.ExceptionInformation[1]));
}

LONG WINAPI OnFault(EXCEPTION_POINTERS* pointers) {
  if (pointers != nullptr && pointers->ExceptionRecord != nullptr) {
    const EXCEPTION_RECORD& kRecord{*pointers->ExceptionRecord};

    rgf::app::Logf(
        "[rgf] unhandled exception %lX at %llX\n", kRecord.ExceptionCode,
        static_cast<std::uint64_t>(
            rgf::core::PointerCast<std::uintptr_t>(kRecord.ExceptionAddress)));

    LogOrigin(kRecord.ExceptionAddress);
    LogAccess(kRecord);
  }

  LPTOP_LEVEL_EXCEPTION_FILTER previous{PreviousFilter()};
  if (previous != nullptr) {
    return previous(pointers);
  }

  return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

FaultLogger::FaultLogger() noexcept {
  PreviousFilter() = SetUnhandledExceptionFilter(
      /*lpTopLevelExceptionFilter = */ &OnFault);
}

FaultLogger::~FaultLogger() {
  std::ignore = SetUnhandledExceptionFilter(
      /*lpTopLevelExceptionFilter = */ PreviousFilter());
  PreviousFilter() = nullptr;
}

}  // namespace integrations::fc3::session
