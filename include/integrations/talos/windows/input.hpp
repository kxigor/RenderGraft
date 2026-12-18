#pragma once

#include <windows.h>

#include <array>
#include <cstddef>

namespace integrations::talos::windows_profile {

inline constexpr std::size_t kMouseButtons{5};

struct MouseInput {
  USHORT flags{};
  USHORT reserved{};
  USHORT buttonFlags{};
  SHORT buttonData{};
  ULONG rawButtons{};
  LONG x{};
  LONG y{};
  ULONG extraInformation{};
};

struct RawInput {
  RAWINPUTHEADER header{};
  std::array<std::byte, sizeof(RAWINPUT) - sizeof(RAWINPUTHEADER)> payload{};
};

static_assert(sizeof(MouseInput) == sizeof(RAWMOUSE));
static_assert(offsetof(MouseInput, buttonFlags) ==
              offsetof(RAWMOUSE, usButtonFlags));
static_assert(offsetof(MouseInput, x) == offsetof(RAWMOUSE, lLastX));
static_assert(sizeof(RawInput) == sizeof(RAWINPUT));

}  // namespace integrations::talos::windows_profile
