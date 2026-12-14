#pragma once

#include "internal/kind.hpp"

namespace integrations::fc3::esp {

constexpr float kDrawDistance{150.0F};

[[nodiscard]] bool Shown(Kind kind) noexcept;

}  // namespace integrations::fc3::esp
