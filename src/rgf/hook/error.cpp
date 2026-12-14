#include <rgf/core/error.hpp>
#include <rgf/hook/error.hpp>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace rgf::hook {

const char* CategoryName([[maybe_unused]] std::type_identity<Error> tag) {
  return "rgf::hook";
}

std::string_view Describe(Error error) {
  switch (error) {
    case Error::HookAlreadyApplied:
      return "the hook is already applied: the table slot already holds the "
             "detour";
    case Error::HookNotApplied:
      return "the hook is not applied: there is no saved original to put "
             "back into the table slot";
    case Error::DetourNotSet:
      return "the hook has no detour: SetDetour must name one before the "
             "hook can be enabled";
    case Error::SlotNotReadable:
      return "the table slot is not readable: the address is not committed, "
             "or the page denies access";
    case Error::WindowNotFound:
      return "the window was not found: the handle is null or no longer "
             "names a live window";
    case Error::InlineNotExecutable:
      return "the inline hook requires executable memory and a readable entry";
    case Error::InlineEntryUnsupported:
      return "the inline hook cannot relocate the target entry";
    case Error::InlineTargetBound:
      return "the inline hook entry overlaps an existing binding";
    case Error::InlineAlreadyEnabled:
      return "the inline hook is already enabled";
    case Error::InlineEntryChanged:
      return "the inline hook entry changed since it was bound";
    default:
      return "unknown rgf::hook error";
  }
}

const std::error_category& ErrorCategory() { return core::CategoryOf<Error>(); }

// NOLINTNEXTLINE(readability-identifier-naming)
std::error_code make_error_code(Error error) {
  return core::MakeErrorCode(error);
}

}  // namespace rgf::hook
