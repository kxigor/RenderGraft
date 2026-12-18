#include <sys/mman.h>
#include <unistd.h>

#include <atomic>
#include <bit>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <optional>
#include <rgf/hook/error.hpp>
#include <rgf/hook/vmt_hook.hpp>
#include <rgf/hook/vtable.hpp>
#include <rgf/process/memory.hpp>
#include <sstream>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

namespace rgf::hook {

namespace {

[[nodiscard]] std::expected<void*, std::error_code> ReadSlot(
    void* const* slot) noexcept {
  if (!process::IsReadable(static_cast<const void*>(slot), sizeof(void*))) {
    return std::unexpected{make_error_code(Error::SlotNotReadable)};
  }
  return *slot;
}

[[nodiscard]] std::optional<int> QueryReadOnlyProtection(
    std::uintptr_t begin, std::uintptr_t end) noexcept {
  try {
    std::ifstream maps{"/proc/self/maps"};
    std::string line;
    while (std::getline(maps, line)) {
      std::istringstream fields{line};
      std::uintptr_t start{};
      std::uintptr_t finish{};
      std::string perms;
      char dash{};
      if (!(fields >> std::hex >> start >> dash >> finish >> perms) ||
          dash != '-') {
        continue;
      }
      if (begin >= start && end <= finish) {
        int prot{PROT_NONE};
        if (perms.contains('r')) {
          prot |= PROT_READ;
        }
        if (perms.contains('x')) {
          prot |= PROT_EXEC;
        }
        return prot;
      }
    }
  } catch (...) {
    return std::nullopt;
  }
  return std::nullopt;
}

void StoreSlot(void** slot, void* value) noexcept {
  std::atomic_ref<void*>{*slot}.store(value, std::memory_order_release);
}

[[nodiscard]] std::expected<void, std::error_code> WriteProtectedSlot(
    void** slot, void* value) noexcept {
  const auto kRawPageSize{sysconf(_SC_PAGESIZE)};
  if (kRawPageSize <= 0) {
    return std::unexpected{std::error_code{errno, std::generic_category()}};
  }
  const auto kPageSize{static_cast<std::uintptr_t>(kRawPageSize)};
  const std::uintptr_t kBegin{std::bit_cast<std::uintptr_t>(slot)};
  const std::uintptr_t kEnd{kBegin + sizeof(void*)};
  const auto kOrigProt{QueryReadOnlyProtection(kBegin, kEnd)};
  if (!kOrigProt) {
    return std::unexpected{make_error_code(Error::SlotNotReadable)};
  }

  const std::uintptr_t kPageBegin{kBegin & ~(kPageSize - 1)};
  const std::uintptr_t kPageEnd{(kEnd + kPageSize - 1) & ~(kPageSize - 1)};
  const std::size_t kLength{kPageEnd - kPageBegin};
  auto* const kPageAddr{std::bit_cast<void*>(kPageBegin)};

  if (mprotect(kPageAddr, kLength, PROT_READ | PROT_WRITE) != 0) {
    return std::unexpected{std::error_code{errno, std::generic_category()}};
  }

  StoreSlot(slot, value);

  if (mprotect(kPageAddr, kLength, *kOrigProt) != 0) {
    return std::unexpected{std::error_code{errno, std::generic_category()}};
  }
  return {};
}

}  // namespace

std::expected<VmtHook, std::error_code> VmtHook::Create(
    Vtable table, std::size_t index) noexcept {
  if (table.Get() == nullptr) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  void** const kSlot{table.Slot(index)};

  const std::expected<void*, std::error_code> kOriginal{ReadSlot(kSlot)};
  if (!kOriginal) {
    return std::unexpected{kOriginal.error()};
  }

  return VmtHook{kSlot, *kOriginal};
}

VmtHook::VmtHook(void** slot, void* original) noexcept
    : slot_{slot}, original_{original} {}

VmtHook::VmtHook(VmtHook&& other) noexcept
    : isEnabled_{std::exchange(other.isEnabled_, false)},
      detour_{std::exchange(other.detour_, nullptr)},
      slot_{std::exchange(other.slot_, nullptr)},
      original_{std::exchange(other.original_, nullptr)} {}

VmtHook::~VmtHook() { std::ignore = Disable(); }

std::expected<void, std::error_code> VmtHook::SetDetourRaw(
    void* detour) noexcept {
  if (slot_ == nullptr) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  if (isEnabled_) {
    return std::unexpected{make_error_code(Error::HookAlreadyApplied)};
  }

  detour_ = detour;
  return {};
}

void* VmtHook::OriginalRaw() const noexcept { return original_; }

std::expected<void, std::error_code> VmtHook::Enable() noexcept {
  if (slot_ == nullptr) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  if (detour_ == nullptr) {
    return std::unexpected{make_error_code(Error::DetourNotSet)};
  }
  if (isEnabled_) {
    return std::unexpected{make_error_code(Error::HookAlreadyApplied)};
  }

  return SetEnabled(true);
}

std::expected<void, std::error_code> VmtHook::Disable() noexcept {
  if (slot_ == nullptr) {
    return {};
  }
  if (!isEnabled_) {
    return std::unexpected{make_error_code(Error::HookNotApplied)};
  }

  return SetEnabled(false);
}

std::expected<void, std::error_code> VmtHook::SetEnabled(
    bool isEnabled) noexcept {
  void* const kTarget{isEnabled ? detour_ : original_};
  if (process::IsWritable(static_cast<const void*>(slot_), sizeof(void*))) {
    StoreSlot(slot_, kTarget);
    isEnabled_ = isEnabled;
    return {};
  }

  const auto kWritten{WriteProtectedSlot(slot_, kTarget)};
  if (!kWritten) {
    return kWritten;
  }

  isEnabled_ = isEnabled;
  return {};
}

}  // namespace rgf::hook
