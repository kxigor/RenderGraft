#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <span>
#include <system_error>

#include "instruction.hpp"

namespace rgf::hook::internal {

inline constexpr std::size_t kEntryJumpSize{1 + sizeof(std::int32_t)};
inline constexpr std::size_t kMaxEntrySize{kEntryJumpSize +
                                           kMaxInstructionSize - 1};

struct FreeTrampoline {
  void operator()(std::uint8_t* address) const noexcept;
};

struct Trampoline {
  std::unique_ptr<std::uint8_t, FreeTrampoline> code;
  std::array<std::uint8_t, kMaxEntrySize> entry{};
  std::array<std::uint8_t, kEntryJumpSize> patch{};
  std::size_t entrySize{};
};

[[nodiscard]] std::expected<std::span<const std::uint8_t>, std::error_code>
ReadEntry(std::uintptr_t target) noexcept;

[[nodiscard]] std::expected<void, std::error_code> CheckDetour(
    std::uintptr_t detour) noexcept;

[[nodiscard]] std::expected<Trampoline, std::error_code> BuildTrampoline(
    std::uintptr_t target, std::uintptr_t detour,
    std::span<const std::uint8_t> bytes) noexcept;

}  // namespace rgf::hook::internal
