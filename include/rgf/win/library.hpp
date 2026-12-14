#pragma once

#include <windows.h>

#include <expected>
#include <system_error>

namespace rgf::win {

class Library {
 public:
  [[nodiscard]] static std::expected<Library, std::error_code> LoadSystem(
      PCWSTR name) noexcept;

  Library(const Library&) = delete;
  Library& operator=(const Library&) = delete;
  Library(Library&& other) noexcept;
  Library& operator=(Library&&) = delete;
  ~Library();

  [[nodiscard]] HMODULE Get() const noexcept;
  [[nodiscard]] HMODULE Release() noexcept;
  [[nodiscard]] std::expected<void, std::error_code> Reset() noexcept;

 private:
  explicit Library(HMODULE module) noexcept;

  HMODULE module_{};
};

}  // namespace rgf::win
