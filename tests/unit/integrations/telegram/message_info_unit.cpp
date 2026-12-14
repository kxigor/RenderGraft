#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <rgf/integrations/telegram/message_info.hpp>
#include <rgf/process/error.hpp>
#include <system_error>

#include "internal/message_layout.hpp"
#include "message_fixture.hpp"

namespace {

namespace telegram = rgf::integrations::telegram::internal;
using rgf::integrations::telegram::MessageInfo;
using rgf::test::telegram::kFromPeerId;

class MessageInfoUnit : public rgf::test::telegram::MessageFixture {
 protected:
  void ExpectBadAddress() const {
    const auto kInfo{MessageInfo::Read(Message())};
    ASSERT_FALSE(kInfo.has_value());
    EXPECT_EQ(kInfo.error(), std::make_error_code(std::errc::bad_address));
  }

  void ExpectUnreadable() const {
    const auto kInfo{MessageInfo::Read(Message())};
    ASSERT_FALSE(kInfo.has_value());
    EXPECT_EQ(kInfo.error(),
              rgf::process::make_error_code(rgf::process::Error::NotReadable));
  }
};

}  // namespace

TEST_F(MessageInfoUnit, ReadsTheModelIdsAndOutgoingFlag) {
  const auto kInfo{MessageInfo::Read(Message())};

  ASSERT_TRUE(kInfo.has_value());
  EXPECT_EQ(kInfo->MessageId(), kMessageId);
  EXPECT_EQ(kInfo->DialogPeerId(), kDialogPeerId);
  EXPECT_EQ(kInfo->FromPeerId(), kFromPeerId);
  EXPECT_TRUE(kInfo->IsOutgoing());
}

TEST_F(MessageInfoUnit, PreservesNegativeClientMessageIds) {
  constexpr std::int64_t kClientId{-0x10000000000LL};
  Fields().messageId = kClientId;
  StoreFields();

  const auto kInfo{MessageInfo::Read(Message())};

  ASSERT_TRUE(kInfo.has_value());
  EXPECT_EQ(kInfo->MessageId(), kClientId);
}

TEST_F(MessageInfoUnit, PreservesPeerTypeBitsWithoutConvertingToBotApiIds) {
  const std::array kPeerIds{0x1234ULL, (1ULL << 48U) | 0x1234ULL,
                            (2ULL << 48U) | 0x1234ULL};
  for (const std::uint64_t kPeerId : kPeerIds) {
    Store64(DialogPeerBytes(), telegram::kPeerIdOffset, kPeerId);
    Store64(FromPeerBytes(), telegram::kPeerIdOffset, kPeerId);

    const auto kInfo{MessageInfo::Read(Message())};

    ASSERT_TRUE(kInfo.has_value());
    EXPECT_EQ(kInfo->DialogPeerId(), kPeerId);
    EXPECT_EQ(kInfo->FromPeerId(), kPeerId);
  }
}

TEST_F(MessageInfoUnit, ReportsTheStoredFromPeerIncludingTheDialogFallback) {
  Fields().from = Address(DialogPeerBytes().data());
  StoreFields();

  const auto kInfo{MessageInfo::Read(Message())};

  ASSERT_TRUE(kInfo.has_value());
  EXPECT_EQ(kInfo->FromPeerId(), kDialogPeerId);
  EXPECT_EQ(kInfo->DialogPeerId(), kDialogPeerId);
}

TEST_F(MessageInfoUnit, UsesOnlyTheInternalOutgoingBit) {
  // Raw MTProto's out bit and unrelated internal flags must not mean outgoing.
  constexpr std::uint64_t kOtherFlags{(1ULL << 1U) | (1ULL << 63U)};
  Fields().flags = kOtherFlags;
  StoreFields();

  const auto kInfo{MessageInfo::Read(Message())};

  ASSERT_TRUE(kInfo.has_value());
  EXPECT_FALSE(kInfo->IsOutgoing());
}

TEST_F(MessageInfoUnit, OwnsAnImmutableCopyAfterTheHostStateChanges) {
  const auto kInfo{MessageInfo::Read(Message())};
  ASSERT_TRUE(kInfo.has_value());
  const MessageInfo kCopy{*kInfo};
  constexpr std::int64_t kNewId{17};
  constexpr std::uint64_t kOtherPeer{0x9876};
  Fields().messageId = kNewId;
  Fields().flags = 0;
  StoreFields();
  Store64(DialogPeerBytes(), telegram::kPeerIdOffset, kOtherPeer);
  Store64(FromPeerBytes(), telegram::kPeerIdOffset, kOtherPeer);

  const auto kUpdated{MessageInfo::Read(Message())};

  ASSERT_TRUE(kUpdated.has_value());
  EXPECT_EQ(kUpdated->MessageId(), kNewId);
  EXPECT_FALSE(kUpdated->IsOutgoing());
  EXPECT_EQ(kCopy.MessageId(), kMessageId);
  EXPECT_EQ(kCopy.DialogPeerId(), kDialogPeerId);
  EXPECT_EQ(kCopy.FromPeerId(), kFromPeerId);
  EXPECT_TRUE(kCopy.IsOutgoing());
}

TEST_F(MessageInfoUnit, RejectsANullHistoryItem) {
  Store64(MessageBytes(), telegram::kMessageItemOffset, 0);

  ExpectBadAddress();
}

TEST_F(MessageInfoUnit, RejectsANullHistory) {
  Fields().history = 0;
  StoreFields();

  ExpectBadAddress();
}

TEST_F(MessageInfoUnit, RejectsANullDialogPeer) {
  Store64(HistoryBytes(), telegram::kHistoryPeerOffset, 0);

  ExpectBadAddress();
}

TEST_F(MessageInfoUnit, RejectsANullFromPeer) {
  Fields().from = 0;
  StoreFields();

  ExpectBadAddress();
}

TEST_F(MessageInfoUnit, PreservesAnUnreadableHistoryItemError) {
  Store64(MessageBytes(), telegram::kMessageItemOffset, kUnreadablePointer);

  ExpectUnreadable();
}

TEST_F(MessageInfoUnit, PreservesAnUnreadableHistoryError) {
  Fields().history = kUnreadablePointer;
  StoreFields();

  ExpectUnreadable();
}

TEST_F(MessageInfoUnit, PreservesAnUnreadableDialogPeerError) {
  Store64(HistoryBytes(), telegram::kHistoryPeerOffset, kUnreadablePointer);

  ExpectUnreadable();
}

TEST_F(MessageInfoUnit, PreservesAnUnreadableFromPeerError) {
  Fields().from = kUnreadablePointer;
  StoreFields();

  ExpectUnreadable();
}

TEST_F(MessageInfoUnit, RejectsForeignPointersWhoseFieldAddressWouldOverflow) {
  Store64(MessageBytes(), telegram::kMessageItemOffset,
          std::numeric_limits<std::uint64_t>::max());

  ExpectBadAddress();
}

TEST_F(MessageInfoUnit, RejectsForeignHistoryPointersThatCannotFitTheReader) {
  Fields().history = std::numeric_limits<std::uint64_t>::max();
  StoreFields();

  ExpectBadAddress();
}
