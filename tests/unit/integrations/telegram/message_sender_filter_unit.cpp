#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <rgf/integrations/telegram/message_info.hpp>
#include <rgf/integrations/telegram/message_sender_filter.hpp>
#include <system_error>

#include "internal/message_layout.hpp"
#include "message_fixture.hpp"

namespace {

namespace telegram = rgf::integrations::telegram::internal;
using rgf::integrations::telegram::MessageInfo;
using rgf::integrations::telegram::MessageSenderFilter;
using rgf::test::telegram::kFromPeerId;
using MessageSenderFilterUnit = rgf::test::telegram::MessageFixture;

constexpr unsigned int kPeerTypeShift{48};

void ExpectInvalidUserId(std::uint64_t userId) {
  const auto kFilter{MessageSenderFilter::ForUser(userId)};
  ASSERT_FALSE(kFilter.has_value());
  EXPECT_EQ(kFilter.error(), std::make_error_code(std::errc::invalid_argument));
}

}  // namespace

TEST(MessageSenderFilter, RejectsZeroAndNonUserPeerIds) {
  ExpectInvalidUserId(0);
  ExpectInvalidUserId(1ULL << kPeerTypeShift);
  ExpectInvalidUserId((2ULL << kPeerTypeShift) | kFromPeerId);
  ExpectInvalidUserId(std::numeric_limits<std::uint64_t>::max());
}

TEST(MessageSenderFilter, AcceptsTheLargestUntaggedUserId) {
  constexpr std::uint64_t kUserId{(1ULL << kPeerTypeShift) - 1};

  const auto kFilter{MessageSenderFilter::ForUser(kUserId)};

  EXPECT_TRUE(kFilter.has_value());
}

TEST_F(MessageSenderFilterUnit, MatchesTheRequestedModelSender) {
  const auto kFilter{MessageSenderFilter::ForUser(kFromPeerId)};
  const auto kInfo{MessageInfo::Read(Message())};
  ASSERT_TRUE(kFilter.has_value());
  ASSERT_TRUE(kInfo.has_value());

  EXPECT_TRUE(kFilter->Matches(*kInfo));
}

TEST_F(MessageSenderFilterUnit, RejectsMessagesFromAnotherPerson) {
  Store64(FromPeerBytes(), telegram::kPeerIdOffset, kFromPeerId + 1);
  const auto kFilter{MessageSenderFilter::ForUser(kFromPeerId)};
  const auto kInfo{MessageInfo::Read(Message())};
  ASSERT_TRUE(kFilter.has_value());
  ASSERT_TRUE(kInfo.has_value());

  EXPECT_FALSE(kFilter->Matches(*kInfo));
}

TEST_F(MessageSenderFilterUnit, KeepsTheChannelTypeWhenMatchingSenderIds) {
  constexpr std::uint64_t kChannelPeerId{(2ULL << kPeerTypeShift) |
                                         kFromPeerId};
  Store64(FromPeerBytes(), telegram::kPeerIdOffset, kChannelPeerId);
  const auto kFilter{MessageSenderFilter::ForUser(kFromPeerId)};
  const auto kInfo{MessageInfo::Read(Message())};
  ASSERT_TRUE(kFilter.has_value());
  ASSERT_TRUE(kInfo.has_value());

  EXPECT_FALSE(kFilter->Matches(*kInfo));
}

TEST_F(MessageSenderFilterUnit, DialogIdentityCannotReplaceTheSender) {
  Store64(DialogPeerBytes(), telegram::kPeerIdOffset, kFromPeerId);
  Store64(FromPeerBytes(), telegram::kPeerIdOffset, kFromPeerId + 1);
  const auto kFilter{MessageSenderFilter::ForUser(kFromPeerId)};
  const auto kInfo{MessageInfo::Read(Message())};
  ASSERT_TRUE(kFilter.has_value());
  ASSERT_TRUE(kInfo.has_value());

  EXPECT_FALSE(kFilter->Matches(*kInfo));
}

TEST_F(MessageSenderFilterUnit, OutgoingStateDoesNotChangeTheSenderMatch) {
  const auto kFilter{MessageSenderFilter::ForUser(kFromPeerId)};
  const auto kOutgoing{MessageInfo::Read(Message())};
  Fields().flags = 0;
  StoreFields();
  const auto kIncoming{MessageInfo::Read(Message())};
  ASSERT_TRUE(kFilter.has_value());
  ASSERT_TRUE(kOutgoing.has_value());
  ASSERT_TRUE(kIncoming.has_value());

  EXPECT_TRUE(kFilter->Matches(*kOutgoing));
  EXPECT_TRUE(kFilter->Matches(*kIncoming));
}
