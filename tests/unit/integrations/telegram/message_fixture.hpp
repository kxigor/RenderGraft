#pragma once

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <rgf/core/cast.hpp>
#include <rgf/integrations/telegram/internal/message.hpp>
#include <rgf/process/memory.hpp>
#include <span>

#include "internal/message_layout.hpp"

namespace rgf::test::telegram {

namespace model = rgf::integrations::telegram::internal;

inline constexpr std::uint64_t kFromPeerId{0x5678};

class MessageFixture : public ::testing::Test {
 protected:
  static constexpr std::int64_t kMessageId{0x12345678abc};
  static constexpr std::uint64_t kDialogPeerId{(2ULL << 48U) | 0x3456ULL};
  static constexpr std::uint64_t kUnreadablePointer{1};

  [[nodiscard]] static std::uint64_t Address(const void* pointer) noexcept {
    return rgf::core::PointerCast<std::uintptr_t>(pointer);
  }

  static void Store64(std::span<std::byte> bytes, std::size_t offset,
                      std::uint64_t value) noexcept {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
  }

  void SetUp() override {
    rgf::process::ForgetReadableRegions();
    Store64(message_, model::kMessageItemOffset, Address(item_.data()));
    Store64(history_, model::kHistoryPeerOffset, Address(dialogPeer_.data()));
    Store64(dialogPeer_, model::kPeerIdOffset, kDialogPeerId);
    Store64(fromPeer_, model::kPeerIdOffset, kFromPeerId);
    fields_.history = Address(history_.data());
    fields_.from = Address(fromPeer_.data());
    StoreFields();
  }

  void TearDown() override { rgf::process::ForgetReadableRegions(); }

  [[nodiscard]] const model::Message& Message() const noexcept {
    return *rgf::core::PointerCast<const model::Message*>(message_.data());
  }

  void StoreFields() noexcept {
    std::memcpy(item_.data() + model::kItemIdOffset, &fields_, sizeof(fields_));
  }

  [[nodiscard]] model::MessageFields& Fields() noexcept { return fields_; }
  [[nodiscard]] std::span<std::byte> MessageBytes() noexcept {
    return message_;
  }
  [[nodiscard]] std::span<std::byte> HistoryBytes() noexcept {
    return history_;
  }
  [[nodiscard]] std::span<std::byte> DialogPeerBytes() noexcept {
    return dialogPeer_;
  }
  [[nodiscard]] std::span<std::byte> FromPeerBytes() noexcept {
    return fromPeer_;
  }

 private:
  std::array<std::byte, model::kMessageItemOffset + sizeof(std::uint64_t)>
      message_{};
  std::array<std::byte, model::kItemIdOffset + sizeof(model::MessageFields)>
      item_{};
  std::array<std::byte, model::kHistoryPeerOffset + sizeof(std::uint64_t)>
      history_{};
  std::array<std::byte, model::kPeerIdOffset + sizeof(std::uint64_t)>
      dialogPeer_{};
  std::array<std::byte, model::kPeerIdOffset + sizeof(std::uint64_t)>
      fromPeer_{};
  model::MessageFields fields_{.messageId = kMessageId,
                               .history = 0,
                               .from = 0,
                               .cachedDisplayFrom = kUnreadablePointer,
                               .flags = model::kOutgoingFlag};
};

}  // namespace rgf::test::telegram
