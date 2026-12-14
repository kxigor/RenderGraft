#pragma once

#include <rgf/integrations/fc3/internal/kind.hpp>

namespace rgf::esp {

constexpr float kDrawDistance{150.0F};

[[nodiscard]] bool Shown(integrations::fc3::Kind kind) noexcept;

}  // namespace rgf::esp
