#pragma once

#include <rgf/render/qt/drawing_types.hpp>
#include <rgf/render/qt/paint_api.hpp>

namespace rgf::render::qt {

class RasterTextHook;
class RasterImageHook;

class RasterCanvas {
 public:
  RasterCanvas(const RasterCanvas&) = delete;
  RasterCanvas& operator=(const RasterCanvas&) = delete;

  RasterCanvas(RasterCanvas&&) = delete;
  RasterCanvas& operator=(RasterCanvas&&) = delete;

  ~RasterCanvas() = default;

  void FillRect(const RectF& rectangle, const Color& color) const noexcept;

 private:
  friend class RasterTextHook;
  friend class RasterImageHook;

  RasterCanvas(PaintEngine& engine, FillColorFn fillColor) noexcept;

  PaintEngine& kEngine_;
  const FillColorFn kFillColor_;
};

}  // namespace rgf::render::qt
