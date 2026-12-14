#pragma once

#include <rgf/render/qt/internal/paint_api.hpp>

namespace rgf::render::qt::internal {

struct Painter {
  PaintEngine* engine{nullptr};
  mutable unsigned int engineLookups{};
};

}  // namespace rgf::render::qt::internal

namespace rgf::test {

[[nodiscard]] inline render::qt::internal::PaintEngine* GetPaintEngine(
    const render::qt::internal::Painter* painter) {
  return painter->engine;
}

}  // namespace rgf::test
