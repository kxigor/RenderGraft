#pragma once

#include <rgf/render/qt/paint_api.hpp>

namespace rgf::render::qt {

struct Painter {
  PaintEngine* engine{nullptr};
  mutable unsigned int engineLookups{};
};

}  // namespace rgf::render::qt

namespace rgf::test {

[[nodiscard]] inline render::qt::PaintEngine* GetPaintEngine(
    const render::qt::Painter* painter) {
  return painter->engine;
}

}  // namespace rgf::test
