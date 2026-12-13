#include <windows.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <expected>
#include <memory>
#include <mutex>
#include <new>
#include <rgf/hook/error.hpp>
#include <rgf/hook/inline_hook.hpp>
#include <rgf/win/error.hpp>
#include <span>
#include <system_error>
#include <utility>
#include <vector>

#include "paused_threads.hpp"
#include "trampoline.hpp"

namespace rgf::hook {

namespace {

using internal::kEntryJumpSize;
using internal::Trampoline;

struct EntryRange {
  std::uintptr_t address{};
  std::size_t size{};

  [[nodiscard]] bool Contains(std::uintptr_t other) const noexcept {
    return other >= address && other - address < size;
  }
};

struct Registry {
  std::mutex mutex;
  std::vector<EntryRange> entries;
};

[[nodiscard]] Registry& Bindings() noexcept {
  static Registry registry;
  return registry;
}

[[nodiscard]] std::expected<void, std::error_code> FinishPatch(
    void* target, DWORD previous) noexcept {
  DWORD replaced{};
  if (FlushInstructionCache(GetCurrentProcess(), target, kEntryJumpSize) ==
          FALSE ||
      VirtualProtect(target, kEntryJumpSize, previous, &replaced) == FALSE) {
    return std::unexpected{win::LastError()};
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> ReplaceEntry(
    std::uintptr_t target, std::span<const std::uint8_t> expectedBytes,
    std::span<const std::uint8_t, kEntryJumpSize> replacement) noexcept {
  const auto kCurrent{internal::ReadEntry(target)};
  if (!kCurrent) {
    return std::unexpected{kCurrent.error()};
  }
  if (kCurrent->size() < expectedBytes.size() ||
      !std::ranges::equal(kCurrent->first(expectedBytes.size()),
                          expectedBytes)) {
    return std::unexpected{make_error_code(Error::InlineEntryChanged)};
  }

  auto* address{std::bit_cast<void*>(target)};
  DWORD previous{};
  if (VirtualProtect(address, kEntryJumpSize, PAGE_EXECUTE_READWRITE,
                     &previous) == FALSE) {
    return std::unexpected{win::LastError()};
  }
  std::memcpy(address, replacement.data(), replacement.size());
  const auto kFinished{FinishPatch(address, previous)};
  if (!kFinished) {
    std::memcpy(address, expectedBytes.data(), kEntryJumpSize);
    if (!FinishPatch(address, previous)) {
      std::terminate();
    }
    return std::unexpected{kFinished.error()};
  }
  return {};
}

}  // namespace

class InlineHook::Binding {
 public:
  Binding(std::uintptr_t target, Trampoline trampoline) noexcept
      : kTarget_{target}, kTrampoline_{std::move(trampoline)} {}

  Binding(const Binding&) = delete;
  Binding& operator=(const Binding&) = delete;
  Binding(Binding&&) = delete;
  Binding& operator=(Binding&&) = delete;

  ~Binding() {
    auto& registry{Bindings()};
    const std::scoped_lock kLock{registry.mutex};
    if (enabled_ && !SetEnabled(false)) {
      std::terminate();
    }
    std::erase_if(registry.entries, [this](const EntryRange& entry) {
      return entry.address == kTarget_;
    });
  }

  [[nodiscard]] std::expected<void, std::error_code> Enable() noexcept {
    const std::scoped_lock kLock{Bindings().mutex};
    if (enabled_) {
      return std::unexpected{make_error_code(Error::InlineAlreadyEnabled)};
    }
    return SetEnabled(true);
  }

  [[nodiscard]] std::expected<void, std::error_code> Disable() noexcept {
    const std::scoped_lock kLock{Bindings().mutex};
    return enabled_ ? SetEnabled(false)
                    : std::expected<void, std::error_code>{};
  }

  [[nodiscard]] void* Original() const noexcept {
    return kTrampoline_.code.get();
  }

 private:
  [[nodiscard]] std::expected<void, std::error_code> SetEnabled(
      bool enabled) noexcept {
    const auto kPaused{
        internal::PausedThreads::Acquire(kTarget_, kEntryJumpSize)};
    if (!kPaused) {
      return std::unexpected{kPaused.error()};
    }
    const auto kOriginal{std::span{kTrampoline_.entry}};
    const auto kPatch{std::span{kTrampoline_.patch}};
    const auto kChanged{
        enabled ? ReplaceEntry(kTarget_,
                               kOriginal.first(kTrampoline_.entrySize), kPatch)
                : ReplaceEntry(kTarget_, kPatch,
                               kOriginal.first<kEntryJumpSize>())};
    if (kChanged) {
      enabled_ = enabled;
    }
    return kChanged;
  }

  const std::uintptr_t kTarget_;
  const Trampoline kTrampoline_;
  bool enabled_{};
};

InlineHook::InlineHook() noexcept = default;

InlineHook::InlineHook(std::unique_ptr<Binding> binding) noexcept
    : binding_{std::move(binding)} {}

InlineHook::InlineHook(InlineHook&& other) noexcept = default;

InlineHook::~InlineHook() = default;

std::expected<InlineHook, std::error_code> InlineHook::CreateRaw(
    void* target, void* detour) noexcept {
#if !defined(_M_IX86) && !defined(__i386__) && !defined(_M_X64) && \
    !defined(__x86_64__)
  return std::unexpected{std::make_error_code(std::errc::not_supported)};
#endif
  if (target == nullptr || detour == nullptr || target == detour) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  const auto kTarget{std::bit_cast<std::uintptr_t>(target)};
  const auto kDetour{std::bit_cast<std::uintptr_t>(detour)};
  auto& registry{Bindings()};
  const std::scoped_lock kLock{registry.mutex};
  if (std::ranges::any_of(registry.entries, [kTarget](const EntryRange& entry) {
        return entry.Contains(kTarget);
      })) {
    return std::unexpected{make_error_code(Error::InlineTargetBound)};
  }
  const auto kEntry{internal::ReadEntry(kTarget)};
  if (!kEntry) {
    return std::unexpected{kEntry.error()};
  }
  const auto kChecked{internal::CheckDetour(kDetour)};
  if (!kChecked) {
    return std::unexpected{kChecked.error()};
  }
  auto trampoline{internal::BuildTrampoline(kTarget, kDetour, *kEntry)};
  if (!trampoline) {
    return std::unexpected{trampoline.error()};
  }
  const EntryRange kRange{.address = kTarget, .size = trampoline->entrySize};
  if (std::ranges::any_of(registry.entries, [kRange](const EntryRange& entry) {
        return kRange.Contains(entry.address);
      })) {
    return std::unexpected{make_error_code(Error::InlineTargetBound)};
  }
  try {
    registry.entries.push_back(kRange);
  } catch (const std::bad_alloc&) {
    return std::unexpected{std::make_error_code(std::errc::not_enough_memory)};
  }
  std::unique_ptr<Binding> binding{
      new (std::nothrow) Binding{kTarget, std::move(*trampoline)}};
  if (!binding) {
    registry.entries.pop_back();
    return std::unexpected{std::make_error_code(std::errc::not_enough_memory)};
  }
  return InlineHook{std::move(binding)};
}

void* InlineHook::OriginalRaw() const noexcept {
  return binding_ ? binding_->Original() : nullptr;
}

std::expected<void, std::error_code> InlineHook::Enable() noexcept {
  if (!binding_) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  return binding_->Enable();
}

std::expected<void, std::error_code> InlineHook::Disable() noexcept {
  return binding_ ? binding_->Disable()
                  : std::expected<void, std::error_code>{};
}

}  // namespace rgf::hook
