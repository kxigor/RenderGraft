#pragma once

#include <cstdint>
#include <rgf/integrations/fc3/internal/kind.hpp>

namespace rgf::esp {

[[nodiscard]] std::uint32_t ColourOf(
    const integrations::fc3::EntityInfo& entity,
    integrations::fc3::Kind kind) noexcept;

}  // namespace rgf::esp
