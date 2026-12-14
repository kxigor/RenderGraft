#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace rgf::render::qt::internal {

struct PointF {
  double x;
  double y;
};

struct RectF {
  double x;
  double y;
  double width;
  double height;
};

struct Color {
  std::int32_t spec;
  std::uint16_t alpha;
  std::uint16_t red;
  std::uint16_t green;
  std::uint16_t blue;
  std::uint16_t padding;
};

inline constexpr std::size_t kPointFSize{16};
inline constexpr std::size_t kPointFYOffset{8};
inline constexpr std::size_t kRectFSize{32};
inline constexpr std::size_t kRectFHeightOffset{24};
inline constexpr std::size_t kColorSize{16};
inline constexpr std::size_t kColorAlphaOffset{4};
inline constexpr std::size_t kColorRedOffset{6};
inline constexpr std::size_t kColorGreenOffset{8};
inline constexpr std::size_t kColorBlueOffset{10};

static_assert(std::is_standard_layout_v<PointF>);
static_assert(std::is_standard_layout_v<RectF>);
static_assert(std::is_standard_layout_v<Color>);

static_assert(sizeof(PointF) == kPointFSize);
static_assert(offsetof(PointF, y) == kPointFYOffset);
static_assert(sizeof(RectF) == kRectFSize);
static_assert(offsetof(RectF, height) == kRectFHeightOffset);
static_assert(sizeof(Color) == kColorSize);
static_assert(offsetof(Color, alpha) == kColorAlphaOffset);
static_assert(offsetof(Color, red) == kColorRedOffset);
static_assert(offsetof(Color, green) == kColorGreenOffset);
static_assert(offsetof(Color, blue) == kColorBlueOffset);

}  // namespace rgf::render::qt::internal

namespace rgf::render::qt {

using internal::Color;
using internal::PointF;
using internal::RectF;

}  // namespace rgf::render::qt
