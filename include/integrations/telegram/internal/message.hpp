#pragma once

#include <rgf/qt/internal/paint_api.hpp>

namespace integrations::telegram::internal {

struct Message;
struct PaintContext;

using MessageDrawFn = void (*)(const Message* message,
                               rgf::qt::internal::Painter& painter,
                               const PaintContext& context);

}  // namespace integrations::telegram::internal
