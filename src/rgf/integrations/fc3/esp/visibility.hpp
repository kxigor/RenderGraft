#pragma once

#include "internal/kind.hpp"

namespace rgf::esp {

constexpr float kDrawDistance{150.0F};

[[nodiscard]] bool Shown(integrations::fc3::Kind kind) noexcept;

}  // namespace rgf::esp
