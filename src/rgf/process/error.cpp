#include <rgf/core/error.hpp>
#include <rgf/process/error.hpp>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace rgf::process {

const char* CategoryName([[maybe_unused]] std::type_identity<Error> tag) {
  return "rgf::process";
}

std::string_view Describe(Error error) {
  switch (error) {
    case Error::ModuleNotFound:
      return "the module is not loaded in this process";
    case Error::NotReadable:
      return "the address is not readable: it is not committed, the page "
             "denies access, or the read would leave the region";
    case Error::NotWritable:
      return "the address is not writable: the page is read-only, guarded, or "
             "the write would leave the region";
    case Error::BadPattern:
      return "the signature is not a run of hex byte and ? tokens";
    case Error::PatternNotFound:
      return "the signature does not occur in the module";
    default:
      return "unknown rgf::process error";
  }
}

const std::error_category& ErrorCategory() { return core::CategoryOf<Error>(); }

// NOLINTNEXTLINE(readability-identifier-naming)
std::error_code make_error_code(Error error) {
  return core::MakeErrorCode(error);
}

}  // namespace rgf::process
