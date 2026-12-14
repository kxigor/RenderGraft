#pragma once

#include <dxgi.h>
#include <windows.h>

#include <cstdint>
#include <expected>
#include <rgf/render/frame.hpp>
#include <system_error>

namespace rgf::render::dxgi {

struct SurfaceSize {
  std::uint32_t width{};
  std::uint32_t height{};
};

[[nodiscard]] SurfaceSize BackBufferSize() noexcept;

[[nodiscard]] HWND OverlayWindow() noexcept;

[[nodiscard]] std::expected<void, std::error_code> DrawOverlayFrame(
    IDXGISwapChain* swapChain, FrameCallback onFrame) noexcept;

void ShutdownOverlay() noexcept;

}  // namespace rgf::render::dxgi
