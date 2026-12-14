#include "trampoline.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <expected>
#include <limits>
#include <memory>
#include <rgf/hook/error.hpp>
#include <rgf/win/error.hpp>
#include <span>
#include <system_error>
#include <utility>

namespace rgf::hook::internal {

namespace {

constexpr std::size_t kConditionalJumpSize{2 + sizeof(std::int32_t)};
constexpr std::size_t kRelayHeaderSize{2 + sizeof(std::int32_t)};
constexpr std::size_t kRelaySize{kRelayHeaderSize + sizeof(std::uintptr_t)};
constexpr auto kRel32Min{std::numeric_limits<std::int32_t>::min()};
constexpr auto kRel32Max{std::numeric_limits<std::int32_t>::max()};
constexpr std::uint8_t kCall{0xe8};
constexpr std::uint8_t kJump{0xe9};
constexpr std::uint8_t kExtended{0x0f};
constexpr std::uint8_t kConditionalJump{0x80};
constexpr std::uint8_t kIndirect{0xff};
constexpr std::uint8_t kRipIndirectJump{0x25};
constexpr std::uint8_t kNop{0x90};
constexpr std::uint8_t kInt3{0xcc};
constexpr DWORD kPageAccessMask{0xff};

using Allocation = std::unique_ptr<std::uint8_t, FreeTrampoline>;

struct Relocation {
  Instruction instruction;
  std::size_t entryOffset{};
  std::size_t copyOffset{};
  std::uintptr_t destination{};
  bool internalBranch{};
};

struct Plan {
  std::array<Relocation, kEntryJumpSize> instructions{};
  std::size_t count{};
  std::size_t entrySize{};
  std::size_t copySize{};
  bool jumpBack{};
};

struct AllocationRange {
  std::int64_t first{};
  std::int64_t last{std::numeric_limits<std::int64_t>::max()};

  void Intersect(std::int64_t minimum, std::int64_t maximum) noexcept {
    first = std::max(first, minimum);
    last = std::min(last, maximum);
  }
};

[[nodiscard]] std::expected<MEMORY_BASIC_INFORMATION, std::error_code> Query(
    std::uintptr_t address) noexcept {
  MEMORY_BASIC_INFORMATION region{};
  if (VirtualQuery(std::bit_cast<const void*>(address), &region,
                   sizeof(region)) == 0) {
    return std::unexpected{win::LastError()};
  }
  return region;
}

[[nodiscard]] std::expected<MEMORY_BASIC_INFORMATION, std::error_code>
ExecutableRegion(std::uintptr_t address, bool read) noexcept {
  const auto kRegion{Query(address)};
  if (!kRegion) {
    return std::unexpected{kRegion.error()};
  }
  const auto kAccess{kRegion->Protect & kPageAccessMask};
  if (kRegion->State != MEM_COMMIT || (kRegion->Protect & PAGE_GUARD) != 0 ||
      (kAccess != PAGE_EXECUTE_READ && kAccess != PAGE_EXECUTE_READWRITE &&
       kAccess != PAGE_EXECUTE_WRITECOPY &&
       (read || kAccess != PAGE_EXECUTE))) {
    return std::unexpected{make_error_code(Error::InlineNotExecutable)};
  }
  return kRegion;
}

[[nodiscard]] bool RelativeBranch(const Instruction& instruction) noexcept {
  return instruction.displacement && !instruction.displacement->ripRelative;
}

[[nodiscard]] std::size_t CopySize(const Instruction& instruction) noexcept {
  if (!RelativeBranch(instruction)) {
    return instruction.size;
  }
  return instruction.flow == Flow::ConditionalJump ? kConditionalJumpSize
                                                   : kEntryJumpSize;
}

[[nodiscard]] bool Padding(std::span<const std::uint8_t> bytes) noexcept {
  const auto kByte{bytes.front()};
  return (kByte == 0 || kByte == kNop || kByte == kInt3) &&
         std::ranges::all_of(
             bytes, [kByte](std::uint8_t value) { return value == kByte; });
}

[[nodiscard]] std::expected<Plan, std::error_code> PlanEntry(
    std::span<const std::uint8_t> bytes) noexcept {
  if (bytes.size() < kEntryJumpSize) {
    return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
  }
  Plan plan{};
  while (plan.entrySize < kEntryJumpSize) {
    const auto kInstruction{DecodeInstruction(bytes.subspan(plan.entrySize))};
    if (!kInstruction) {
      return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
    }
    plan.instructions.at(plan.count++) =
        Relocation{.instruction = *kInstruction,
                   .entryOffset = plan.entrySize,
                   .copyOffset = plan.copySize};
    plan.entrySize += kInstruction->size;
    plan.copySize += CopySize(*kInstruction);
    plan.jumpBack =
        kInstruction->flow != Flow::Jump && kInstruction->flow != Flow::Return;
    if (kInstruction->flow == Flow::Call && plan.entrySize < kEntryJumpSize) {
      return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
    }
    if (!plan.jumpBack && plan.entrySize < kEntryJumpSize) {
      if (!Padding(bytes.first(kEntryJumpSize).subspan(plan.entrySize))) {
        return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
      }
      plan.entrySize = kEntryJumpSize;
    }
  }
  return plan;
}

[[nodiscard]] std::uintptr_t ReadDestination(
    std::span<const std::uint8_t> bytes, std::uintptr_t next,
    const Displacement& displacement) noexcept {
  if (displacement.size == sizeof(std::int8_t)) {
    const auto kDelta{
        std::bit_cast<std::int8_t>(bytes.subspan(displacement.offset).front())};
    return next + static_cast<std::uintptr_t>(kDelta);
  }
  std::int32_t delta{};
  std::memcpy(&delta, bytes.data() + displacement.offset, sizeof(delta));
  return next + static_cast<std::uintptr_t>(delta);
}

[[nodiscard]] std::expected<void, std::error_code> ResolveDestination(
    Relocation& relocation, const Plan& plan, std::uintptr_t target,
    std::span<const std::uint8_t> bytes) noexcept {
  const auto& kDisplacement{relocation.instruction.displacement};
  if (!kDisplacement) {
    return {};
  }
  const auto kNext{target + relocation.entryOffset +
                   relocation.instruction.size};
  const auto kDestination{ReadDestination(bytes.subspan(relocation.entryOffset),
                                          kNext, *kDisplacement)};
  relocation.destination = kDestination;
  if (relocation.instruction.flow == Flow::Call &&
      !kDisplacement->ripRelative && kDestination == kNext) {
    return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
  }
  const auto kOffset{kDestination - target};
  if (kDisplacement->ripRelative) {
    if (kOffset < kEntryJumpSize) {
      return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
    }
  } else if (kOffset < plan.entrySize) {
    for (const auto& instruction :
         std::span{plan.instructions}.first(plan.count)) {
      if (instruction.entryOffset == kOffset) {
        relocation.destination = instruction.copyOffset;
        relocation.internalBranch = true;
        return {};
      }
    }
    return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
  }
  return {};
}

[[nodiscard]] std::expected<AllocationRange, std::error_code> FindRange(
    const Plan& plan, std::uintptr_t target, std::size_t relayOffset) noexcept {
  AllocationRange range{};
  const auto kEntryNext{static_cast<std::int64_t>(target) +
                        static_cast<std::int64_t>(kEntryJumpSize) -
                        static_cast<std::int64_t>(relayOffset)};
  range.Intersect(kEntryNext + kRel32Min, kEntryNext + kRel32Max);
  for (const auto& relocation :
       std::span{plan.instructions}.first(plan.count)) {
    if (!relocation.instruction.displacement || relocation.internalBranch) {
      continue;
    }
    if (!std::in_range<std::int64_t>(relocation.destination)) {
      return std::unexpected{make_error_code(Error::InlineEntryUnsupported)};
    }
    const auto kNextOffset{relocation.copyOffset +
                           CopySize(relocation.instruction)};
    const auto kAnchor{static_cast<std::int64_t>(relocation.destination) -
                       static_cast<std::int64_t>(kNextOffset)};
    range.Intersect(kAnchor - kRel32Max, kAnchor - kRel32Min);
  }
  if (plan.jumpBack) {
    const auto kAnchor{
        static_cast<std::int64_t>(target + plan.entrySize) -
        static_cast<std::int64_t>(plan.copySize + kEntryJumpSize)};
    range.Intersect(kAnchor - kRel32Max, kAnchor - kRel32Min);
  }
  return range;
}

[[nodiscard]] std::expected<Allocation, std::error_code> Allocate(
    std::size_t size, std::uintptr_t address = 0) noexcept {
  Allocation allocation{static_cast<std::uint8_t*>(
      VirtualAlloc(std::bit_cast<void*>(address), size,
                   MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))};
  if (!allocation) {
    return std::unexpected{win::LastError()};
  }
  return allocation;
}

[[nodiscard]] std::uintptr_t AlignUp(std::uintptr_t value,
                                     std::uintptr_t granularity) noexcept {
  return (value + granularity - 1) / granularity * granularity;
}

[[nodiscard]] std::expected<Allocation, std::error_code> AllocateInRange(
    AllocationRange range, std::size_t size) noexcept {
  SYSTEM_INFO info{};
  GetSystemInfo(&info);
  range.Intersect(
      std::bit_cast<std::intptr_t>(info.lpMinimumApplicationAddress),
      std::bit_cast<std::intptr_t>(info.lpMaximumApplicationAddress) -
          static_cast<std::int64_t>(size) + 1);
  auto failure{std::make_error_code(std::errc::not_enough_memory)};
  if (range.first > range.last) {
    return std::unexpected{failure};
  }
  const auto kGranularity{info.dwAllocationGranularity};
  auto address{AlignUp(static_cast<std::uintptr_t>(range.first), kGranularity)};
  while (std::cmp_less_equal(address, range.last)) {
    const auto kRegion{Query(address)};
    if (!kRegion) {
      return std::unexpected{kRegion.error()};
    }
    const auto kEnd{std::bit_cast<std::uintptr_t>(kRegion->BaseAddress) +
                    kRegion->RegionSize};
    if (kRegion->State == MEM_FREE && size <= kEnd - address) {
      auto allocation{Allocate(size, address)};
      if (allocation || allocation.error().value() != ERROR_INVALID_ADDRESS) {
        return allocation;
      }
      failure = allocation.error();
      address += kGranularity;
    } else {
      address = AlignUp(kEnd, kGranularity);
    }
  }
  return std::unexpected{failure};
}

void WriteRel32(std::uint8_t* field, std::uintptr_t next,
                std::uintptr_t destination) noexcept {
  const auto kDelta{static_cast<std::uint32_t>(destination - next)};
  std::memcpy(field, &kDelta, sizeof(kDelta));
}

void WriteJump(std::uint8_t* output, std::uintptr_t address,
               std::uintptr_t destination) noexcept {
  *output = kJump;
  WriteRel32(output + 1, address + kEntryJumpSize, destination);
}

void EmitCopy(std::uint8_t* output, std::span<const std::uint8_t> input,
              const Relocation& relocation, std::uintptr_t base) noexcept {
  const auto& kInstruction{relocation.instruction};
  const auto kNext{base + relocation.copyOffset + CopySize(kInstruction)};
  const auto kDestination{relocation.internalBranch
                              ? base + relocation.destination
                              : relocation.destination};
  if (RelativeBranch(kInstruction)) {
    if (kInstruction.flow == Flow::ConditionalJump) {
      output[0] = kExtended;
      output[1] =
          static_cast<std::uint8_t>(kConditionalJump | kInstruction.condition);
      WriteRel32(output + 2, kNext, kDestination);
    } else {
      *output = kInstruction.flow == Flow::Call ? kCall : kJump;
      WriteRel32(output + 1, kNext, kDestination);
    }
    return;
  }
  std::memcpy(output, input.data() + relocation.entryOffset, kInstruction.size);
  if (kInstruction.displacement) {
    WriteRel32(output + kInstruction.displacement->offset, kNext, kDestination);
  }
}

[[nodiscard]] std::expected<void, std::error_code> MakeExecutable(
    std::uint8_t* code, std::size_t size) noexcept {
  DWORD previous{};
  if (VirtualProtect(code, size, PAGE_EXECUTE_READ, &previous) == FALSE ||
      FlushInstructionCache(GetCurrentProcess(), code, size) == FALSE) {
    return std::unexpected{win::LastError()};
  }
  return {};
}

[[nodiscard]] std::expected<Allocation, std::error_code> AllocateTrampoline(
    const Plan& plan, std::uintptr_t target, std::size_t relayOffset,
    std::size_t size) noexcept {
  if (!kHas64BitPointers) {
    return Allocate(size);
  }
  const auto kRange{FindRange(plan, target, relayOffset)};
  if (!kRange) {
    return std::unexpected{kRange.error()};
  }
  return AllocateInRange(*kRange, size);
}

}  // namespace

void FreeTrampoline::operator()(std::uint8_t* address) const noexcept {
  if (VirtualFree(address, 0, MEM_RELEASE) == FALSE) {
    std::terminate();
  }
}

std::expected<std::span<const std::uint8_t>, std::error_code> ReadEntry(
    std::uintptr_t target) noexcept {
  const auto kRegion{ExecutableRegion(target, true)};
  if (!kRegion) {
    return std::unexpected{kRegion.error()};
  }
  const auto kBase{std::bit_cast<std::uintptr_t>(kRegion->BaseAddress)};
  return std::span{std::bit_cast<const std::uint8_t*>(target),
                   std::min<std::size_t>(kRegion->RegionSize - (target - kBase),
                                         kMaxEntrySize)};
}

std::expected<void, std::error_code> CheckDetour(
    std::uintptr_t detour) noexcept {
  const auto kRegion{ExecutableRegion(detour, false)};
  if (!kRegion) {
    return std::unexpected{kRegion.error()};
  }
  return {};
}

std::expected<Trampoline, std::error_code> BuildTrampoline(
    std::uintptr_t target, std::uintptr_t detour,
    std::span<const std::uint8_t> bytes) noexcept {
  Trampoline trampoline{};
  std::ranges::copy(bytes, trampoline.entry.begin());
  bytes = std::span{trampoline.entry}.first(bytes.size());
  auto plan{PlanEntry(bytes)};
  if (!plan) {
    return std::unexpected{plan.error()};
  }
  if (detour - target < plan->entrySize) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  const auto kInstructions{std::span{plan->instructions}.first(plan->count)};
  for (auto& relocation : kInstructions) {
    const auto kResolved{ResolveDestination(relocation, *plan, target, bytes)};
    if (!kResolved) {
      return std::unexpected{kResolved.error()};
    }
  }
  const auto kRelayOffset{plan->copySize +
                          (plan->jumpBack ? kEntryJumpSize : 0)};
  const auto kSize{kRelayOffset + (kHas64BitPointers ? kRelaySize : 0)};
  auto allocation{AllocateTrampoline(*plan, target, kRelayOffset, kSize)};
  if (!allocation) {
    return std::unexpected{allocation.error()};
  }
  auto* code{allocation->get()};
  const auto kBase{std::bit_cast<std::uintptr_t>(code)};
  for (const auto& relocation : kInstructions) {
    EmitCopy(code + relocation.copyOffset, bytes, relocation, kBase);
  }
  if (plan->jumpBack) {
    WriteJump(code + plan->copySize, kBase + plan->copySize,
              target + plan->entrySize);
  }
  if (kHas64BitPointers) {
    auto* relay{code + kRelayOffset};
    std::fill_n(relay, kRelayHeaderSize, std::uint8_t{0});
    relay[0] = kIndirect;
    relay[1] = kRipIndirectJump;
    std::memcpy(relay + kRelayHeaderSize, &detour, sizeof(detour));
  }
  const auto kExecutable{MakeExecutable(code, kSize)};
  if (!kExecutable) {
    return std::unexpected{kExecutable.error()};
  }
  trampoline.code = std::move(*allocation);
  trampoline.entrySize = plan->entrySize;
  WriteJump(trampoline.patch.data(), target,
            kHas64BitPointers ? kBase + kRelayOffset : detour);
  return trampoline;
}

}  // namespace rgf::hook::internal
