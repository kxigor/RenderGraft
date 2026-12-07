#pragma once

#include <string>
#include <system_error>
#include <type_traits>

namespace rgf::core {

template <typename Enum>
class ErrorCategory final : public std::error_category {
 public:
  [[nodiscard]] const char* name() const noexcept override {
    return CategoryName(std::type_identity<Enum>{});
  }

  [[nodiscard]] std::string message(int condition) const override {
    return std::string{Describe(static_cast<Enum>(condition))};
  }
};

template <typename Enum>
[[nodiscard]] const std::error_category& CategoryOf() {
  static const ErrorCategory<Enum> kCategory{};
  return kCategory;
}

template <typename Enum>
[[nodiscard]] std::error_code MakeErrorCode(Enum error) {
  return std::error_code{static_cast<int>(error), CategoryOf<Enum>()};
}

}  // namespace rgf::core
