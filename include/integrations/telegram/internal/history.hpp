#pragma once

#include <rgf/render/qt/internal/paint_api.hpp>

namespace integrations::telegram::internal {

using HistoryPaintFn = void (*)(rgf::render::qt::internal::Widget* widget,
                                rgf::render::qt::internal::PaintEvent* event);

}  // namespace integrations::telegram::internal
