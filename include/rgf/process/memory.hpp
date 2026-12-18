#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <rgf/process/error.hpp>
#include <system_error>
#include <type_traits>

namespace rgf::process {

#ifdef _WIN32
[[nodiscard]] std::expected<std::uintptr_t, std::error_code> ModuleBase(
    PCWSTR name) noexcept;

[[nodiscard]] bool IsReadable(LPCVOID address, SIZE_T size) noexcept;

[[nodiscard]] bool IsWritable(LPCVOID address, SIZE_T size) noexcept;
#else
[[nodiscard]] std::expected<std::uintptr_t, std::error_code> ModuleBase(
    const char* name) noexcept;

[[nodiscard]] bool IsReadable(const void* address, std::size_t size) noexcept;

[[nodiscard]] bool IsWritable(const void* address, std::size_t size) noexcept;
#endif

void ForgetReadableRegions() noexcept;

struct RegionStats {
  std::uint32_t queries{};
  std::uint32_t hits{};
};

[[nodiscard]] RegionStats ReadableRegionStats() noexcept;

void ForgetRegionStats() noexcept;

template <typename T>
requires std::is_trivially_copyable_v<T>
[[nodiscard]] std::expected<T, std::error_code> ReadAt(
    std::uintptr_t address) noexcept {
  const void* const kSource{std::bit_cast<const void*>(address)};
  if (!IsReadable(kSource, sizeof(T))) {
    return std::unexpected{make_error_code(Error::NotReadable)};
  }

  T value{};
  std::memcpy(static_cast<void*>(&value), kSource, sizeof(T));

  return value;
}

template <typename T>
requires std::is_trivially_copyable_v<T>
[[nodiscard]] std::expected<void, std::error_code> WriteAt(
    std::uintptr_t address, const T& value) noexcept {
  void* const kTarget{std::bit_cast<void*>(address)};
  if (!IsWritable(kTarget, sizeof(T))) {
    return std::unexpected{make_error_code(Error::NotWritable)};
  }

  std::memcpy(kTarget, static_cast<const void*>(&value), sizeof(T));

  return {};
}

template <typename TargetPointer>
requires std::is_unsigned_v<TargetPointer> &&
         (sizeof(TargetPointer) <= sizeof(std::uintptr_t))
[[nodiscard]] std::expected<std::uintptr_t, std::error_code> ReadPointerAs(
    std::uintptr_t address) noexcept {
  return ReadAt<TargetPointer>(address).transform(
      [](TargetPointer value) { return static_cast<std::uintptr_t>(value); });
}

}  // namespace rgf::process
