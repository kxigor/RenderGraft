#pragma once

#include <rgf/render/qt/internal/paint_api.hpp>

namespace integrations::telegram::internal {

struct Message;
struct PaintContext;

using MessageDrawFn = void (*)(const Message* message,
                               rgf::render::qt::internal::Painter& painter,
                               const PaintContext& context);

}  // namespace integrations::telegram::internal
