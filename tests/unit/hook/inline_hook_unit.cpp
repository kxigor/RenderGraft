#include <gtest/gtest.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <latch>
#include <limits>
#include <optional>
#include <rgf/core/cast.hpp>
#include <rgf/hook/error.hpp>
#include <rgf/hook/inline_hook.hpp>
#include <rgf/win/remote_memory.hpp>
#include <span>
#include <stop_token>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>

namespace {

using rgf::hook::Error;
using rgf::hook::InlineHook;
using ProbeFn = int (*)();

constexpr SIZE_T kPageSize{4096};
constexpr std::size_t kCodeSize{32};
constexpr std::size_t kOtherOffset{64};
constexpr std::size_t kReturnOffset{21};
constexpr std::uint8_t kNop{0x90};
constexpr std::uint8_t kMoveEax{0xb8};
constexpr std::uint8_t kReturn{0xc3};
constexpr int kOriginalResult{17};
constexpr int kOtherResult{23};
constexpr int kDetourResult{42};
constexpr int kForwardAddend{100};

static_assert(std::is_nothrow_move_constructible_v<InlineHook>);
static_assert(!std::is_move_assignable_v<InlineHook>);
static_assert(!std::is_copy_constructible_v<InlineHook>);
static_assert(!std::is_copy_assignable_v<InlineHook>);

[[nodiscard]] ProbeFn& Trampoline() noexcept {
  static ProbeFn original{nullptr};
  return original;
}

int Detour() noexcept { return kDetourResult; }

int ForwardDetour() noexcept { return Trampoline()() + kForwardAddend; }

[[nodiscard]] std::array<std::uint8_t, kCodeSize> Code(int result) {
  // Both x86 and x64 return an int through EAX. The NOPs make the entry long
  // enough to exercise a real instruction trampoline in either architecture.
  std::array<std::uint8_t, kCodeSize> code{};
  code.fill(kNop);
  code[0] = kMoveEax;
  std::memcpy(code.data() + 1, &result, sizeof(result));
  code[kReturnOffset] = kReturn;
  return code;
}

class InlineHookUnit : public ::testing::Test {
 protected:
  void SetUp() override {
    void* page{VirtualAlloc(nullptr, kPageSize, MEM_COMMIT | MEM_RESERVE,
                            PAGE_READWRITE)};
    ASSERT_NE(page, nullptr);
    memory_.Reset(GetCurrentProcess(), page);
    const auto kCode{Code(kOriginalResult)};
    const auto kOther{Code(kOtherResult)};
    std::memcpy(page, kCode.data(), kCode.size());
    std::memcpy(static_cast<std::uint8_t*>(page) + kOtherOffset, kOther.data(),
                kOther.size());
    DWORD previous{};
    ASSERT_NE(VirtualProtect(page, kPageSize, PAGE_EXECUTE_READ, &previous),
              FALSE);
    ASSERT_NE(FlushInstructionCache(GetCurrentProcess(), page, kPageSize),
              FALSE);
  }

  void TearDown() override { Trampoline() = nullptr; }

  [[nodiscard]] ProbeFn Target() const noexcept {
    return rgf::core::PointerCast<ProbeFn>(memory_.Get());
  }

  [[nodiscard]] ProbeFn OtherTarget() const noexcept {
    return rgf::core::PointerCast<ProbeFn>(
        static_cast<std::uint8_t*>(memory_.Get()) + kOtherOffset);
  }

  [[nodiscard]] std::array<std::uint8_t, kCodeSize> EntryBytes() const {
    std::array<std::uint8_t, kCodeSize> bytes{};
    std::memcpy(bytes.data(), memory_.Get(), bytes.size());
    return bytes;
  }

  void WriteEntry(std::span<const std::uint8_t> bytes) {
    DWORD previous{};
    ASSERT_NE(
        VirtualProtect(memory_.Get(), bytes.size(), PAGE_READWRITE, &previous),
        FALSE);
    std::memcpy(memory_.Get(), bytes.data(), bytes.size());
    DWORD replaced{};
    ASSERT_NE(VirtualProtect(memory_.Get(), bytes.size(), previous, &replaced),
              FALSE);
    ASSERT_NE(
        FlushInstructionCache(GetCurrentProcess(), memory_.Get(), bytes.size()),
        FALSE);
  }

 private:
  rgf::win::RemoteMemory memory_;
};

}  // namespace

TEST(InlineHook, EmptyOwnerIsSafeAndHasNoOriginal) {
  InlineHook hook;

  EXPECT_EQ(hook.Original<ProbeFn>(), nullptr);
  EXPECT_TRUE(hook.Disable().has_value());
  const auto kEnabled{hook.Enable()};
  ASSERT_FALSE(kEnabled.has_value());
  EXPECT_EQ(kEnabled.error(),
            std::make_error_code(std::errc::invalid_argument));
}

TEST(InlineHook, RejectsMissingOrIdenticalFunctions) {
  const ProbeFn kMissing{nullptr};

  EXPECT_FALSE(InlineHook::Create(kMissing, &Detour).has_value());
  EXPECT_FALSE(InlineHook::Create<ProbeFn>(&Detour, kMissing).has_value());
  EXPECT_FALSE(InlineHook::Create(&Detour, &Detour).has_value());
}

TEST(InlineHook, RejectsNonExecutableMemory) {
  std::array<std::uint8_t, kCodeSize> data{};
  const auto kInvalid{rgf::core::PointerCast<ProbeFn>(data.data())};

  const auto kHook{InlineHook::Create(kInvalid, &Detour)};

  ASSERT_FALSE(kHook.has_value());
  EXPECT_EQ(kHook.error(), Error::InlineNotExecutable);
}

TEST(InlineHook, PreservesTheWin32ErrorForAnInvalidAddress) {
  const auto kInvalid{
      std::bit_cast<ProbeFn>(std::numeric_limits<std::uintptr_t>::max())};

  const auto kHook{InlineHook::Create(kInvalid, &Detour)};

  ASSERT_FALSE(kHook.has_value());
  EXPECT_EQ(kHook.error(),
            (std::error_code{ERROR_INVALID_PARAMETER, std::system_category()}));
}

TEST_F(InlineHookUnit, CreationBuildsTheTrampolineWithoutPatchingTheEntry) {
  const auto kBefore{EntryBytes()};

  const auto kHook{InlineHook::Create(Target(), &Detour)};

  ASSERT_TRUE(kHook.has_value()) << kHook.error().message();
  EXPECT_EQ(Target()(), kOriginalResult);
  EXPECT_EQ(kHook->Original<ProbeFn>()(), kOriginalResult);
  EXPECT_EQ(EntryBytes(), kBefore);
}

TEST_F(InlineHookUnit, EnabledDetourCanCallTheOriginalTrampoline) {
  auto hook{InlineHook::Create(Target(), &ForwardDetour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  Trampoline() = hook->Original<ProbeFn>();

  ASSERT_TRUE(hook->Enable().has_value());

  EXPECT_EQ(Target()(), kOriginalResult + kForwardAddend);
  EXPECT_EQ(Trampoline()(), kOriginalResult);
  ASSERT_TRUE(hook->Disable().has_value());
  EXPECT_EQ(Target()(), kOriginalResult);
}

TEST_F(InlineHookUnit, PreservesTheDestinationOfARelativeCall) {
  constexpr std::size_t kCallSize{1 + sizeof(std::int32_t)};
  constexpr auto kDisplacement{
      static_cast<std::int32_t>(kOtherOffset - kCallSize)};
  std::array<std::uint8_t, kCallSize + 1> code{0xe8};
  std::memcpy(code.data() + 1, &kDisplacement, sizeof(kDisplacement));
  code.back() = kReturn;
  ASSERT_NO_FATAL_FAILURE(WriteEntry(code));

  auto hook{InlineHook::Create(Target(), &ForwardDetour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  Trampoline() = hook->Original<ProbeFn>();

  EXPECT_EQ(Trampoline()(), kOtherResult);
  ASSERT_TRUE(hook->Enable().has_value());
  EXPECT_EQ(Target()(), kOtherResult + kForwardAddend);
  ASSERT_TRUE(hook->Disable().has_value());
  EXPECT_EQ(Target()(), kOtherResult);
}

TEST_F(InlineHookUnit, RedirectsAShortBranchToTheCopiedInstruction) {
  // xor eax,eax; je .next; .next: inc eax; ret
  constexpr std::array<std::uint8_t, 7> kCode{0x31, 0xc0, 0x74,   0x00,
                                              0xff, 0xc0, kReturn};
  ASSERT_NO_FATAL_FAILURE(WriteEntry(kCode));
  const auto kBefore{EntryBytes()};
  auto hook{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  ASSERT_TRUE(hook->Enable().has_value());

  EXPECT_EQ(hook->Original<ProbeFn>()(), 1);
  EXPECT_EQ(Target()(), kDetourResult);
  ASSERT_TRUE(hook->Disable().has_value());
  EXPECT_EQ(EntryBytes(), kBefore);
}

TEST_F(InlineHookUnit, WidensAShortJumpToCodeOutsideTheEntry) {
  constexpr std::uint8_t kDisplacement{kOtherOffset - 2};
  constexpr std::array<std::uint8_t, 5> kCode{0xeb, kDisplacement, kNop, kNop,
                                              kNop};
  ASSERT_NO_FATAL_FAILURE(WriteEntry(kCode));

  auto hook{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  ASSERT_TRUE(hook->Enable().has_value());

  EXPECT_EQ(hook->Original<ProbeFn>()(), kOtherResult);
  EXPECT_EQ(Target()(), kDetourResult);
}

TEST_F(InlineHookUnit, PreservesTheAddressOfAMemoryOperand) {
  const auto kData{std::bit_cast<std::uintptr_t>(OtherTarget()) + 1};
  if constexpr (sizeof(void*) == sizeof(std::uint64_t)) {
    constexpr std::size_t kLoadSize{2 + sizeof(std::int32_t)};
    const auto kNext{std::bit_cast<std::uintptr_t>(Target()) + kLoadSize};
    const auto kDisplacement{static_cast<std::int32_t>(kData - kNext)};
    // mov eax,[rip+disp32]; ret
    std::array<std::uint8_t, kLoadSize + 1> code{0x8b, 0x05};
    std::memcpy(code.data() + 2, &kDisplacement, sizeof(kDisplacement));
    code.back() = kReturn;
    ASSERT_NO_FATAL_FAILURE(WriteEntry(code));
  } else {
    // mov eax,[moffs32]; ret
    std::array<std::uint8_t, 2 + sizeof(kData)> code{0xa1};
    std::memcpy(code.data() + 1, &kData, sizeof(kData));
    code.back() = kReturn;
    ASSERT_NO_FATAL_FAILURE(WriteEntry(code));
  }
  auto hook{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  ASSERT_TRUE(hook->Enable().has_value());

  EXPECT_EQ(hook->Original<ProbeFn>()(), kOtherResult);
  EXPECT_EQ(Target()(), kDetourResult);
}

TEST_F(InlineHookUnit, RefusesAnUnsupportedEntryWithoutWritingAnyBytes) {
  constexpr std::array<std::uint8_t, 2> kLoop{0xe2, 0xfe};
  ASSERT_NO_FATAL_FAILURE(WriteEntry(kLoop));
  const auto kBefore{EntryBytes()};

  const auto kHook{InlineHook::Create(Target(), &Detour)};

  ASSERT_FALSE(kHook.has_value());
  EXPECT_EQ(kHook.error(), Error::InlineEntryUnsupported);
  EXPECT_EQ(EntryBytes(), kBefore);
}

TEST_F(InlineHookUnit, EnableDetectsAnEntryChangedAfterCreation) {
  auto hook{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  const auto kReplacement{Code(kOtherResult)};
  ASSERT_NO_FATAL_FAILURE(WriteEntry(kReplacement));

  const auto kEnabled{hook->Enable()};

  ASSERT_FALSE(kEnabled.has_value());
  EXPECT_EQ(kEnabled.error(), Error::InlineEntryChanged);
  EXPECT_EQ(EntryBytes(), kReplacement);
  EXPECT_EQ(Target()(), kOtherResult);
}

TEST_F(InlineHookUnit, PatchingResumesAThreadExecutingTheTarget) {
  auto hook{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  std::latch started{1};
  std::atomic<bool> badResult{false};
  const auto kTarget{Target()};
  std::jthread worker{[&](std::stop_token stop) {
    started.count_down();
    while (!stop.stop_requested()) {
      const auto kResult{kTarget()};
      if (kResult != kOriginalResult && kResult != kDetourResult) {
        badResult.store(true);
      }
    }
  }};
  started.wait();

  ASSERT_TRUE(hook->Enable().has_value());
  ASSERT_TRUE(hook->Disable().has_value());
  worker.request_stop();
  worker.join();
  EXPECT_FALSE(badResult.load());
  EXPECT_EQ(Target()(), kOriginalResult);
}

TEST_F(InlineHookUnit, DestructionRestoresEveryPatchedByte) {
  const auto kBefore{EntryBytes()};
  {
    auto hook{InlineHook::Create(Target(), &Detour)};
    ASSERT_TRUE(hook.has_value()) << hook.error().message();
    ASSERT_TRUE(hook->Enable().has_value());
    EXPECT_EQ(Target()(), kDetourResult);
    EXPECT_NE(EntryBytes(), kBefore);
  }

  EXPECT_EQ(EntryBytes(), kBefore);
  EXPECT_EQ(Target()(), kOriginalResult);
}

TEST_F(InlineHookUnit, MovingAnEnabledOwnerTransfersItsBinding) {
  auto created{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(created.has_value()) << created.error().message();
  ASSERT_TRUE(created->Enable().has_value());
  const auto kOriginal{created->Original<ProbeFn>()};

  InlineHook moved{std::move(*created)};

  EXPECT_EQ(created->Original<ProbeFn>(), nullptr);
  EXPECT_TRUE(created->Disable().has_value());
  EXPECT_EQ(moved.Original<ProbeFn>(), kOriginal);
  EXPECT_EQ(Target()(), kDetourResult);
  ASSERT_TRUE(moved.Disable().has_value());
  EXPECT_EQ(Target()(), kOriginalResult);
}

TEST_F(InlineHookUnit, RemovingOneOwnerPreservesTheOtherHookAndRuntime) {
  auto created{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(created.has_value()) << created.error().message();
  std::optional<InlineHook> first{std::move(*created)};
  auto second{InlineHook::Create(OtherTarget(), &Detour)};
  ASSERT_TRUE(second.has_value()) << second.error().message();
  ASSERT_TRUE(first->Enable().has_value());
  ASSERT_TRUE(second->Enable().has_value());

  first.reset();

  EXPECT_EQ(Target()(), kOriginalResult);
  EXPECT_EQ(OtherTarget()(), kDetourResult);
  EXPECT_EQ(second->Original<ProbeFn>()(), kOtherResult);
  ASSERT_TRUE(second->Disable().has_value());
  EXPECT_EQ(OtherTarget()(), kOtherResult);
}

TEST_F(InlineHookUnit, FailedDuplicateCreationLeavesTheExistingOwnerUsable) {
  auto first{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(first.has_value()) << first.error().message();

  const auto kDuplicate{InlineHook::Create(Target(), &ForwardDetour)};

  ASSERT_FALSE(kDuplicate.has_value());
  EXPECT_EQ(kDuplicate.error(), Error::InlineTargetBound);
  ASSERT_TRUE(first->Enable().has_value());
  EXPECT_EQ(Target()(), kDetourResult);
  EXPECT_EQ(first->Original<ProbeFn>()(), kOriginalResult);
}

TEST_F(InlineHookUnit, RepeatedEnablePreservesTheEnabledState) {
  auto hook{InlineHook::Create(Target(), &Detour)};
  ASSERT_TRUE(hook.has_value()) << hook.error().message();
  ASSERT_TRUE(hook->Enable().has_value());

  const auto kEnabledAgain{hook->Enable()};

  ASSERT_FALSE(kEnabledAgain.has_value());
  EXPECT_EQ(kEnabledAgain.error(), Error::InlineAlreadyEnabled);
  EXPECT_EQ(Target()(), kDetourResult);
  ASSERT_TRUE(hook->Disable().has_value());
  EXPECT_TRUE(hook->Disable().has_value());
  EXPECT_EQ(Target()(), kOriginalResult);
}
