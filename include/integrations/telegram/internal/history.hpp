#pragma once

#include <rgf/qt/internal/paint_api.hpp>

namespace integrations::telegram::internal {

using HistoryPaintFn = void (*)(rgf::qt::internal::Widget* widget,
                                rgf::qt::internal::PaintEvent* event);

}  // namespace integrations::telegram::internal
