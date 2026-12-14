#pragma once

#include <cstdint>

#include "internal/kind.hpp"

namespace rgf::esp {

[[nodiscard]] std::uint32_t ColourOf(
    const integrations::fc3::EntityInfo& entity,
    integrations::fc3::Kind kind) noexcept;

}  // namespace rgf::esp
