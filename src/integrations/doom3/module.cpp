#include <windows.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <integrations/doom3/internal/layout.hpp>
#include <integrations/doom3/module.hpp>
#include <rgf/app/log.hpp>
#include <rgf/core/cast.hpp>
#include <rgf/process/memory.hpp>
#include <rgf/win/error.hpp>
#include <system_error>

namespace integrations::doom3 {
namespace {

[[nodiscard]] std::error_code Unsupported() noexcept {
  return std::make_error_code(std::errc::not_supported);
}

[[nodiscard]] std::expected<void, std::error_code> CheckImage(
    std::uintptr_t base, std::uint32_t timestamp, std::uint32_t size,
    std::uint32_t entry) noexcept {
  const auto kDos{rgf::process::ReadAt<IMAGE_DOS_HEADER>(base)};
  if (!kDos) {
    return std::unexpected{kDos.error()};
  }
  constexpr LONG kMaxHeaderOffset{4096};
  if (kDos->e_magic != IMAGE_DOS_SIGNATURE || kDos->e_lfanew < 0 ||
      kDos->e_lfanew > kMaxHeaderOffset) {
    return std::unexpected{Unsupported()};
  }
  const auto kHeader{rgf::process::ReadAt<IMAGE_NT_HEADERS32>(
      base + static_cast<std::uintptr_t>(kDos->e_lfanew))};
  if (!kHeader) {
    return std::unexpected{kHeader.error()};
  }
  if (kHeader->Signature != IMAGE_NT_SIGNATURE ||
      kHeader->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
      kHeader->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
      kHeader->FileHeader.TimeDateStamp != timestamp ||
      kHeader->OptionalHeader.SizeOfImage != size ||
      kHeader->OptionalHeader.AddressOfEntryPoint != entry) {
    return std::unexpected{Unsupported()};
  }
  return {};
}

constexpr std::size_t kEntryCheckBytes{8};

struct FunctionCode {
  std::uintptr_t rva;
  std::array<std::uint8_t, kEntryCheckBytes> bytes;
};

[[nodiscard]] std::expected<void, std::error_code> CheckCode(
    std::uintptr_t base) noexcept {
  constexpr std::array<FunctionCode, 7> kFunctions{
      {{.rva = internal::kUpdateViewAnglesRva,
        .bytes = {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec}},
       {.rva = internal::kUpdateDeltaViewAnglesRva,
        .bytes = {0x83, 0xec, 0x10, 0x0f, 0xbf, 0x81, 0x78, 0x0f}},
       {.rva = internal::kGetViewPosRva,
        .bytes = {0x83, 0xec, 0x6c, 0x56, 0x8b, 0xf1, 0x8b, 0x86}},
       {.rva = internal::kGetEyePositionRva,
        .bytes = {0x83, 0xec, 0x10, 0x53, 0x56, 0x57, 0x8b, 0xf1}},
       {.rva = internal::kCanSeeRva,
        .bytes = {0x81, 0xec, 0x90, 0x00, 0x00, 0x00, 0x56, 0x8b}},
       {.rva = internal::kDrawGameRva,
        .bytes = {0x8a, 0x81, 0x80, 0x18, 0x25, 0x00, 0x84, 0xc0}},
       {.rva = internal::kReactionToRva,
        .bytes = {0x56, 0x8b, 0x74, 0x24, 0x08, 0xf6, 0x86, 0xc0}}}};
  for (const auto& function : kFunctions) {
    const auto kCode{
        rgf::process::ReadAt<std::array<std::uint8_t, kEntryCheckBytes>>(
            base + function.rva)};
    if (!kCode) {
      return std::unexpected{kCode.error()};
    }
    if (*kCode != function.bytes) {
      return std::unexpected{Unsupported()};
    }
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CheckInput(
    std::uintptr_t base) noexcept {
  const auto kTable{
      rgf::process::ReadAt<std::uint32_t>(base + internal::kInputRva)};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  if (*kTable != base + internal::kInputTableRva) {
    return std::unexpected{Unsupported()};
  }
  return {};
}

[[nodiscard]] std::expected<std::uintptr_t, std::error_code> Executable() {
  HMODULE executable{};
  if (GetModuleHandleExW(
          /*dwFlags = */ GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
          /*lpModuleName = */ nullptr, /*phModule = */ &executable) == FALSE) {
    return std::unexpected{rgf::win::LastError()};
  }
  constexpr std::uint32_t kTimestamp{0x45ad459a};
  constexpr std::uint32_t kSize{0x27f5000};
  constexpr std::uint32_t kEntry{0x27f4000};
  const auto kBase{rgf::core::PointerCast<std::uintptr_t>(executable)};
  const auto kImage{CheckImage(kBase, kTimestamp, kSize, kEntry)};
  if (!kImage) {
    return std::unexpected{kImage.error()};
  }
  return CheckInput(kBase).transform([kBase] { return kBase; });
}

[[nodiscard]] std::expected<void, std::error_code> CheckGame(
    std::uintptr_t base) {
  constexpr std::uint32_t kTimestamp{0x45ad4942};
  constexpr std::uint32_t kSize{0x562000};
  constexpr std::uint32_t kEntry{0x18d68a};
  const auto kImage{CheckImage(base, kTimestamp, kSize, kEntry)};
  return kImage ? CheckCode(base) : kImage;
}

}  // namespace

void internal::ModuleDeleter::operator()(HMODULE module) const noexcept {
  if (FreeLibrary(/*hLibModule = */ module) == FALSE) {
    rgf::app::LogFailure("releasing gamex86.dll", rgf::win::LastError());
  }
}

std::expected<Module, std::error_code> Module::Locate() {
  if constexpr (sizeof(void*) != sizeof(std::uint32_t)) {
    return std::unexpected{Unsupported()};
  }
  const auto kExecutable{Executable()};
  if (!kExecutable) {
    return std::unexpected{kExecutable.error()};
  }
  HMODULE handle{};
  if (GetModuleHandleExW(/*dwFlags = */ 0, /*lpModuleName = */ L"gamex86.dll",
                         /*phModule = */ &handle) == FALSE) {
    return std::unexpected{rgf::win::LastError()};
  }
  std::unique_ptr<std::remove_pointer_t<HMODULE>, internal::ModuleDeleter>
      owner{handle};
  const auto kBase{rgf::core::PointerCast<std::uintptr_t>(handle)};
  const auto kGame{CheckGame(kBase)};
  if (!kGame) {
    return std::unexpected{kGame.error()};
  }
  const auto kTypes{rgf::process::ReadAt<internal::TypeRange>(
      kBase + internal::kAiTypeRangeRva)};
  if (!kTypes) {
    return std::unexpected{kTypes.error()};
  }
  if (kTypes->first <= 0 || kTypes->last < kTypes->first) {
    return std::unexpected{Unsupported()};
  }
  return Module{owner.release(), *kExecutable, *kTypes};
}

Module::Module(HMODULE module, std::uintptr_t executable,
               internal::TypeRange aiTypes) noexcept
    : module_{module}, kExecutable_{executable}, kAiTypes_{aiTypes} {}

HMODULE Module::Get() const noexcept { return module_.get(); }

std::uintptr_t Module::Base() const noexcept {
  return rgf::core::PointerCast<std::uintptr_t>(Get());
}

std::expected<bool, std::error_code> Module::Mouse4Held() const noexcept {
  return rgf::process::ReadAt<std::uint8_t>(kExecutable_ + internal::kInputRva +
                                            internal::kKeyStateOffset +
                                            internal::kMouse4Key)
      .transform([](std::uint8_t state) { return state != 0; });
}

std::expected<internal::InputState, std::error_code> Module::Input(
    HWND window) const noexcept {
  const auto kBase{kExecutable_ + internal::kInputRva};
  const auto kKeys{
      rgf::process::ReadAt<std::array<std::uint8_t, internal::kKeyCount>>(
          kBase + internal::kKeyStateOffset)};
  const auto kMouse{rgf::process::ReadAt<internal::MousePosition>(
      kBase + internal::kMousePositionOffset)};
  if (!kKeys) {
    return std::unexpected{kKeys.error()};
  }
  if (!kMouse) {
    return std::unexpected{kMouse.error()};
  }
  return internal::InputState{.keys = *kKeys,
                              .mouse = *kMouse,
                              .focused = GetForegroundWindow() == window};
}

void Module::InhibitInput(bool inhibit) const noexcept {
  const auto kInhibit{std::bit_cast<internal::InhibitUsercmdFn>(
      kExecutable_ + internal::kInhibitUsercmdRva)};
  kInhibit(kExecutable_ + internal::kInputRva, 0, internal::kMenuInputSubsystem,
           inhibit);
}

std::expected<bool, std::error_code> Module::Hostile(
    const internal::Actor* actor,
    const internal::Actor* player) const noexcept {
  const auto kTable{rgf::process::ReadAt<std::uint32_t>(
      rgf::core::PointerCast<std::uintptr_t>(actor))};
  if (!kTable) {
    return std::unexpected{kTable.error()};
  }
  const auto kEntry{rgf::process::ReadAt<std::uint32_t>(*kTable)};
  if (!kEntry) {
    return std::unexpected{kEntry.error()};
  }
  const auto kGetType{
      std::bit_cast<internal::GetTypeFn>(static_cast<std::uintptr_t>(*kEntry))};
  const auto kIndex{rgf::process::ReadAt<std::int32_t>(
      kGetType(actor, 0) + internal::kTypeIndexOffset)};
  if (!kIndex) {
    return std::unexpected{kIndex.error()};
  }
  if (*kIndex < kAiTypes_.first || *kIndex > kAiTypes_.last) {
    return false;
  }
  const auto kReaction{
      std::bit_cast<internal::ReactionToFn>(Base() + internal::kReactionToRva)};
  constexpr std::uint32_t kAttackOnSightOrActivation{6};
  return (static_cast<std::uint32_t>(kReaction(actor, 0, player)) &
          kAttackOnSightOrActivation) != 0;
}

internal::DrawGameFn Module::DrawGame() const noexcept {
  return std::bit_cast<internal::DrawGameFn>(Base() + internal::kDrawGameRva);
}

internal::UpdateViewAnglesFn Module::UpdateViewAngles() const noexcept {
  return std::bit_cast<internal::UpdateViewAnglesFn>(
      Base() + internal::kUpdateViewAnglesRva);
}

internal::UpdateDeltaViewAnglesFn Module::UpdateDeltaViewAngles()
    const noexcept {
  return std::bit_cast<internal::UpdateDeltaViewAnglesFn>(
      Base() + internal::kUpdateDeltaViewAnglesRva);
}

void Module::View(const internal::Actor* actor, rgf::math::Vec3& origin,
                  internal::Basis& axis) const noexcept {
  const auto kView{
      std::bit_cast<internal::GetViewPosFn>(Base() + internal::kGetViewPosRva)};
  kView(actor, 0, &origin, &axis);
}

rgf::math::Vec3 Module::Eye(const internal::Actor* actor) const noexcept {
  rgf::math::Vec3 eye{};
  const auto kEye{std::bit_cast<internal::GetEyePositionFn>(
      Base() + internal::kGetEyePositionRva)};
  kEye(actor, 0, &eye);
  return eye;
}

bool Module::CanSee(const internal::Actor* player,
                    const internal::Actor* actor) const noexcept {
  const auto kCanSee{
      std::bit_cast<internal::CanSeeFn>(Base() + internal::kCanSeeRva)};
  return kCanSee(player, 0, actor, false);
}

}  // namespace integrations::doom3
