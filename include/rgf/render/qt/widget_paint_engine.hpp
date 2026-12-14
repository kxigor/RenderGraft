#pragma once

#include <expected>
#include <rgf/render/qt/internal/paint_api.hpp>
#include <system_error>

namespace rgf::render::qt {

[[nodiscard]] std::expected<internal::PaintEngine*, std::error_code>
WidgetPaintEngine(const internal::Widget& widget) noexcept;

}  // namespace rgf::render::qt
