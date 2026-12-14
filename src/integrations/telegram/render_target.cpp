#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <integrations/telegram/render_target.hpp>
#include <rgf/core/cast.hpp>
#include <rgf/render/qt/internal/raster_layout.hpp>
#include <rgf/win/error.hpp>
#include <rgf/win/module_view.hpp>
#include <span>
#include <utility>

#include "internal/build.hpp"

namespace integrations::telegram {

namespace {

[[nodiscard]] std::error_code UnsupportedBuild() noexcept {
  return std::make_error_code(std::errc::not_supported);
}

[[nodiscard]] std::expected<void, std::error_code> ReadBytes(
    const std::byte* address, std::span<std::byte> destination) noexcept {
  SIZE_T read{};
  if (ReadProcessMemory(
          /*hProcess            = */ GetCurrentProcess(),
          /*lpBaseAddress       = */ address,
          /*lpBuffer            = */ destination.data(),
          /*nSize               = */ destination.size(),
          /*lpNumberOfBytesRead = */ &read) == FALSE) {
    return std::unexpected{rgf::win::LastError()};
  }
  if (read != destination.size()) {
    return std::unexpected{
        std::error_code{ERROR_PARTIAL_COPY, std::system_category()}};
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CheckHeaders(
    const std::byte* base) noexcept {
  IMAGE_DOS_HEADER dos{};
  auto read{ReadBytes(base, std::as_writable_bytes(std::span{&dos, 1}))};
  if (!read) {
    return read;
  }
  constexpr LONG kMaxHeaderOffset{4096};
  if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 ||
      dos.e_lfanew > kMaxHeaderOffset) {
    return std::unexpected{UnsupportedBuild()};
  }
  IMAGE_NT_HEADERS64 headers{};
  read = ReadBytes(base + dos.e_lfanew,
                   std::as_writable_bytes(std::span{&headers, 1}));
  if (!read) {
    return read;
  }
  if (headers.Signature != IMAGE_NT_SIGNATURE ||
      headers.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
      headers.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
      headers.FileHeader.TimeDateStamp != internal::kTimestamp ||
      headers.OptionalHeader.SizeOfImage != internal::kImageSize ||
      headers.OptionalHeader.AddressOfEntryPoint != internal::kEntryRva ||
      headers.OptionalHeader.CheckSum != internal::kChecksum) {
    return std::unexpected{UnsupportedBuild()};
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CheckSlot(
    const std::byte* base, std::uintptr_t tableRva, std::size_t slot,
    std::uintptr_t functionRva) noexcept {
  std::uintptr_t function{};
  const auto kRead{ReadBytes(base + tableRva + (slot * sizeof(void*)),
                             std::as_writable_bytes(std::span{&function, 1}))};
  if (!kRead) {
    return kRead;
  }
  if (function != rgf::core::PointerCast<std::uintptr_t>(base + functionRva)) {
    return std::unexpected{UnsupportedBuild()};
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CheckFunction(
    const std::byte* address, std::span<const std::uint8_t> expected) noexcept {
  constexpr std::size_t kMaxCodeBytes{64};
  std::array<std::byte, kMaxCodeBytes> code{};
  const auto kRead{ReadBytes(address, std::span{code}.first(expected.size()))};
  if (!kRead) {
    return kRead;
  }
  if (std::memcmp(code.data(), expected.data(), expected.size()) != 0) {
    return std::unexpected{UnsupportedBuild()};
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CheckCode(
    const std::byte* base) noexcept {
  const auto kGetter{CheckFunction(base + internal::kGetPaintEngineRva,
                                   internal::kGetPaintEngineCode)};
  if (!kGetter) {
    return kGetter;
  }
  const auto kWidgetId{CheckFunction(base + internal::kSetWidgetIdRva,
                                     internal::kSetWidgetIdCode)};
  if (!kWidgetId) {
    return kWidgetId;
  }
  const auto kUpdate{CheckFunction(base + internal::kUpdateWidgetRva,
                                   internal::kUpdateWidgetCode)};
  if (!kUpdate) {
    return kUpdate;
  }
  const auto kDisplayFrom{CheckFunction(base + internal::kElementDisplayFromRva,
                                        internal::kElementDisplayFromCode)};
  if (!kDisplayFrom) {
    return kDisplayFrom;
  }
  const auto kItemId{CheckFunction(base + internal::kItemFullIdRva,
                                   internal::kItemFullIdCode)};
  if (!kItemId) {
    return kItemId;
  }
  return CheckFunction(base + internal::kPaintUserpicRva,
                       internal::kPaintUserpicCode);
}

[[nodiscard]] std::expected<void, std::error_code> CheckHistoryTables(
    const std::byte* base) noexcept {
  constexpr std::array<std::pair<std::uintptr_t, std::uintptr_t>, 2> kPaints{
      {{internal::kHistoryTableRva, internal::kHistoryPaintRva},
       {internal::kTopicHistoryTableRva, internal::kTopicHistoryPaintRva}}};
  for (const auto& [kTable, kPaint] : kPaints) {
    const auto kChecked{
        CheckSlot(base, kTable, internal::kHistoryPaintSlot, kPaint)};
    if (!kChecked) {
      return kChecked;
    }
  }
  for (const auto kTable :
       std::array{internal::kHistoryPaintDeviceTableRva,
                  internal::kTopicHistoryPaintDeviceTableRva}) {
    const auto kChecked{CheckSlot(
        base, kTable, rgf::render::qt::internal::kPaintDeviceRedirectedSlot,
        internal::kWidgetRedirectedRva)};
    if (!kChecked) {
      return kChecked;
    }
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CheckImageTables(
    const std::byte* base) noexcept {
  const auto kHistories{CheckHistoryTables(base)};
  if (!kHistories) {
    return kHistories;
  }
  constexpr std::array<std::pair<std::size_t, std::uintptr_t>, 5> kSlots{
      {{rgf::render::qt::internal::kDrawPixmapRectSlot,
        internal::kDrawPixmapRectRva},
       {rgf::render::qt::internal::kDrawTiledPixmapSlot,
        internal::kDrawTiledPixmapRva},
       {rgf::render::qt::internal::kDrawImageRectSlot,
        internal::kDrawImageRectRva},
       {rgf::render::qt::internal::kDrawPixmapPointSlot,
        internal::kDrawPixmapPointRva},
       {rgf::render::qt::internal::kDrawImagePointSlot,
        internal::kDrawImagePointRva}}};
  for (const auto& [kSlot, kFunctionRva] : kSlots) {
    const auto kChecked{
        CheckSlot(base, internal::kRasterVtableRva, kSlot, kFunctionRva)};
    if (!kChecked) {
      return kChecked;
    }
  }
  return {};
}

[[nodiscard]] std::expected<void, std::error_code> CheckTables(
    const std::byte* base) noexcept {
  const auto kMessage{CheckSlot(base, internal::kMessageTableRva,
                                internal::kMessageDrawSlot,
                                internal::kMessageDrawRva)};
  if (!kMessage) {
    return kMessage;
  }
  const auto kText{CheckSlot(base, internal::kRasterVtableRva,
                             rgf::render::qt::internal::kDrawTextItemSlot,
                             internal::kDrawTextItemRva)};
  if (!kText) {
    return kText;
  }
  const auto kFill{CheckSlot(base, internal::kRasterVtableRva,
                             rgf::render::qt::internal::kFillColorSlot,
                             internal::kFillColorRva)};
  if (!kFill) {
    return kFill;
  }
  return CheckImageTables(base);
}

}  // namespace

std::expected<RenderTarget, std::error_code> RenderTarget::Locate() {
  if constexpr (sizeof(void*) != sizeof(std::uint64_t)) {
    return std::unexpected{UnsupportedBuild()};
  }
  const auto kModule{rgf::win::ModuleView::Executable()};
  if (!kModule) {
    return std::unexpected{kModule.error()};
  }
  auto* const kBase{rgf::core::PointerCast<std::byte*>(kModule->Get())};
  const auto kHeaders{CheckHeaders(kBase)};
  if (!kHeaders) {
    return std::unexpected{kHeaders.error()};
  }
  const auto kTables{CheckTables(kBase)};
  if (!kTables) {
    return std::unexpected{kTables.error()};
  }
  const auto kCode{CheckCode(kBase)};
  if (!kCode) {
    return std::unexpected{kCode.error()};
  }
  return RenderTarget{kBase};
}

RenderTarget::RenderTarget(std::byte* base) noexcept : base_{base} {}

rgf::hook::Vtable RenderTarget::MessageTable() const noexcept {
  return rgf::hook::Vtable{
      rgf::core::PointerCast<void**>(base_ + internal::kMessageTableRva)};
}

rgf::hook::Vtable RenderTarget::HistoryTable() const noexcept {
  return rgf::hook::Vtable{
      rgf::core::PointerCast<void**>(base_ + internal::kHistoryTableRva)};
}

rgf::hook::Vtable RenderTarget::TopicHistoryTable() const noexcept {
  return rgf::hook::Vtable{
      rgf::core::PointerCast<void**>(base_ + internal::kTopicHistoryTableRva)};
}

void** RenderTarget::RasterTable() const noexcept {
  return rgf::core::PointerCast<void**>(base_ + internal::kRasterVtableRva);
}

rgf::render::qt::internal::GetPaintEngineFn RenderTarget::PaintEngine()
    const noexcept {
  return rgf::core::PointerCast<rgf::render::qt::internal::GetPaintEngineFn>(
      base_ + internal::kGetPaintEngineRva);
}

internal::PaintPeerUserpicFn RenderTarget::UserpicPaint() const noexcept {
  return rgf::core::PointerCast<internal::PaintPeerUserpicFn>(
      base_ + internal::kPaintUserpicRva);
}

rgf::render::qt::WidgetUpdater RenderTarget::WidgetUpdates() const noexcept {
  return rgf::render::qt::WidgetUpdater{
      rgf::core::PointerCast<rgf::render::qt::internal::WidgetMapper**>(
          base_ + internal::kWidgetMapperRva),
      rgf::core::PointerCast<rgf::render::qt::internal::UpdateWidgetFn>(
          base_ + internal::kUpdateWidgetRva)};
}

}  // namespace integrations::telegram
