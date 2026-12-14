#pragma once

#include <cstdint>

#include "internal/kind.hpp"

namespace integrations::fc3::esp {

[[nodiscard]] std::uint32_t ColourOf(const EntityInfo& entity,
                                     Kind kind) noexcept;

}  // namespace integrations::fc3::esp
