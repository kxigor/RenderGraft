#pragma once

#include <cstddef>

namespace rgf::render::qt {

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

inline constexpr std::size_t kHostPointerSize{8};

inline constexpr std::size_t kDrawPixmapRectSlot{15};
inline constexpr std::size_t kDrawTextItemSlot{16};
inline constexpr std::size_t kDrawTiledPixmapSlot{17};
inline constexpr std::size_t kDrawImageRectSlot{18};
inline constexpr std::size_t kFillColorSlot{39};
inline constexpr std::size_t kDrawPixmapPointSlot{42};
inline constexpr std::size_t kDrawImagePointSlot{43};
inline constexpr std::size_t kPaintDeviceRedirectedSlot{5};

}  // namespace rgf::render::qt
