#pragma once

#include <cstdint>

namespace rgf::render {

struct SurfaceSize {
  std::uint32_t width{};
  std::uint32_t height{};
};

using SurfaceSizeCallback = SurfaceSize() noexcept;

using FrameCallback = void (*)() noexcept;

}  // namespace rgf::render
