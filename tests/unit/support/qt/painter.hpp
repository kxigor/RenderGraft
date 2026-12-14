#pragma once

#include <rgf/qt/internal/paint_api.hpp>

namespace rgf::qt::internal {

struct Painter {
  PaintEngine* engine{nullptr};
  mutable unsigned int engineLookups{};
};

}  // namespace rgf::qt::internal

namespace rgf::test {

[[nodiscard]] inline qt::internal::PaintEngine* GetPaintEngine(
    const qt::internal::Painter* painter) {
  return painter->engine;
}

}  // namespace rgf::test
