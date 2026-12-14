#pragma once

#include <cstdint>
#include <rgf/math/screen_types.hpp>
#include <string_view>

namespace rgf::ui {

void DrawLabelledBox(const math::ScreenRect& rect, std::string_view label,
                     std::uint32_t color) noexcept;

}  // namespace rgf::ui
