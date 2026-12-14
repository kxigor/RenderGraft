#pragma once

namespace rgf::math {

struct ScreenPoint {
  float x{};
  float y{};
};

struct ScreenRect {
  float left{};
  float top{};
  float right{};
  float bottom{};
};

}  // namespace rgf::math
