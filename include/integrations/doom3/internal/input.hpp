#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace rgf::integrations::doom3::internal {

inline constexpr std::size_t kKeyCount{254};
inline constexpr std::size_t kInsertKey{143};
inline constexpr std::size_t kMouse1Key{187};
inline constexpr std::size_t kMouse2Key{188};
inline constexpr std::uintptr_t kMouse4Key{190};

struct MousePosition {
  std::int32_t x{};
  std::int32_t y{};
};

struct InputState {
  std::array<std::uint8_t, kKeyCount> keys{};
  MousePosition mouse{};
  bool focused{};
};

}  // namespace rgf::integrations::doom3::internal
