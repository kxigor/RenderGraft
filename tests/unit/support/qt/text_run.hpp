#pragma once

#include <rgf/qt/drawing_types.hpp>
#include <rgf/qt/internal/raster_layout.hpp>

namespace rgf::test {

struct TextRun {
  qt::PointF position;
  qt::internal::TextItem item;
};

inline constexpr TextRun kSampleText{
    .position = {.x = 20.0, .y = 30.0},
    .item = {.descent = 224, .ascent = 848, .width = 5616}};

}  // namespace rgf::test
