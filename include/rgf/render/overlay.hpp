#pragma once

#include <windows.h>

#include <cstdint>
#include <rgf/render/frame.hpp>

namespace rgf::render {

struct SurfaceSize {
  std::uint32_t width{};
  std::uint32_t height{};
};

[[nodiscard]] SurfaceSize BackBufferSize() noexcept;

[[nodiscard]] HWND OverlayWindow() noexcept;

void ShutdownOverlay() noexcept;

}  // namespace rgf::render
