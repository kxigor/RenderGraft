#include <exception>
#include <rgf/win/error.hpp>
#include <rgf/win/library.hpp>
#include <utility>

namespace rgf::win {

std::expected<Library, std::error_code> Library::LoadSystem(
    PCWSTR name) noexcept {
  if (name == nullptr) {
    return std::unexpected{std::make_error_code(std::errc::invalid_argument)};
  }
  HMODULE module{LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)};
  if (module == nullptr) {
    return std::unexpected{LastError()};
  }
  return Library{module};
}

Library::Library(HMODULE module) noexcept : module_{module} {}
Library::Library(Library&& other) noexcept : module_{other.Release()} {}

Library::~Library() {
  if (!Reset()) {
    std::terminate();
  }
}

HMODULE Library::Get() const noexcept { return module_; }
HMODULE Library::Release() noexcept { return std::exchange(module_, nullptr); }

std::expected<void, std::error_code> Library::Reset() noexcept {
  if (module_ != nullptr) {
    if (FreeLibrary(module_) == FALSE) {
      return std::unexpected{LastError()};
    }
    module_ = nullptr;
  }
  return {};
}

}  // namespace rgf::win
