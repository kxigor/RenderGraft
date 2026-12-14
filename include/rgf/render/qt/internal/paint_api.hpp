#pragma once

#include <cstddef>

namespace rgf::render::qt::internal {

// Foreign ABI verified against Qt 6.12.0 built with MSVC for Windows x64.
// Layouts, function signatures, and virtual slots describe that host build.
// Executable addresses and build validation belong to the adapter.

struct Painter;
struct Widget;
struct PaintEvent;
struct PaintEngine;
struct WidgetMapper;
struct RectF;
struct Color;

using GetPaintEngineFn = PaintEngine* (*)(const Painter* painter);
using FillColorFn = void (*)(PaintEngine* engine, const RectF& rectangle,
                             const Color& color);
using UpdateWidgetFn = void (*)(Widget* widget);

inline constexpr std::size_t kWidgetHostPointerSize{8};

}  // namespace rgf::render::qt::internal
