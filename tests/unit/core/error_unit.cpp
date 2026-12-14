#include <gtest/gtest.h>

#include <cstdint>
#include <rgf/core/error.hpp>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace {

enum class TestError : std::uint8_t { Missing = 1, Empty };

[[nodiscard]] constexpr const char* CategoryName(
    [[maybe_unused]] std::type_identity<TestError> tag) noexcept {
  return "test";
}

[[nodiscard]] constexpr std::string_view Describe(TestError error) noexcept {
  return error == TestError::Missing ? "missing" : "empty";
}

TEST(CoreError, PreservesTheValueAndUsesTheEnumDescription) {
  const auto kError{rgf::core::MakeErrorCode(TestError::Empty)};
  EXPECT_EQ(kError.value(), static_cast<int>(TestError::Empty));
  EXPECT_STREQ(kError.category().name(), "test");
  EXPECT_EQ(kError.message(), "empty");
}

TEST(CoreError, SharesOneCategoryAcrossValuesOfTheSameEnum) {
  const auto kMissing{rgf::core::MakeErrorCode(TestError::Missing)};
  const auto kEmpty{rgf::core::MakeErrorCode(TestError::Empty)};
  const std::error_code kGeneric{kMissing.value(), std::generic_category()};
  EXPECT_EQ(&kMissing.category(), &kEmpty.category());
  EXPECT_EQ(kMissing.message(), "missing");
  EXPECT_NE(kMissing, kGeneric);
}

}  // namespace
