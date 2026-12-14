#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace rgf::hook::internal {

inline constexpr std::size_t kMaxInstructionSize{15};
inline constexpr bool kHas64BitPointers{sizeof(std::uintptr_t) ==
                                        sizeof(std::uint64_t)};

enum class Flow : std::uint8_t { Next, Call, Jump, ConditionalJump, Return };

struct Displacement {
  std::size_t offset{};
  std::size_t size{};
  bool ripRelative{};
};

struct Instruction {
  std::size_t size{};
  Flow flow{Flow::Next};
  std::optional<Displacement> displacement;
  std::uint8_t condition{};
};

[[nodiscard]] std::optional<Instruction> DecodeInstruction(
    std::span<const std::uint8_t> bytes) noexcept;

}  // namespace rgf::hook::internal
