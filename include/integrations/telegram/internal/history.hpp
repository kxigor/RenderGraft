#pragma once

#include <rgf/render/qt/paint_api.hpp>

namespace integrations::telegram::internal {

using HistoryPaintFn = void (*)(rgf::render::qt::Widget* widget,
                                rgf::render::qt::PaintEvent* event);

}  // namespace integrations::telegram::internal
