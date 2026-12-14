#pragma once

#include <expected>
#include <rgf/render/qt/paint_api.hpp>
#include <system_error>

namespace rgf::render::qt {

[[nodiscard]] std::expected<PaintEngine*, std::error_code> WidgetPaintEngine(
    const Widget& widget) noexcept;

}  // namespace rgf::render::qt
