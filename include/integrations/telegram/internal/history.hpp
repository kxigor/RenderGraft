#pragma once

#include <rgf/qt/internal/paint_api.hpp>

namespace rgf::integrations::telegram::internal {

using HistoryPaintFn = void (*)(qt::internal::Widget* widget,
                                qt::internal::PaintEvent* event);

}  // namespace rgf::integrations::telegram::internal
