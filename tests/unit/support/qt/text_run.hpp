#pragma once

#include <rgf/render/qt/drawing_types.hpp>
#include <rgf/render/qt/internal/raster_layout.hpp>

namespace rgf::test {

struct TextRun {
  render::qt::PointF position;
  render::qt::internal::TextItem item;
};

inline constexpr TextRun kSampleText{
    .position = {.x = 20.0, .y = 30.0},
    .item = {.descent = 224, .ascent = 848, .width = 5616}};

}  // namespace rgf::test
