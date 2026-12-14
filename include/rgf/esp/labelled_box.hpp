#pragma once

#include <cstdint>
#include <rgf/math/screen_types.hpp>
#include <string_view>

namespace rgf::esp {

void DrawLabelledBox(const math::ScreenRect& rect, std::string_view label,
                     std::uint32_t color) noexcept;

}  // namespace rgf::esp
