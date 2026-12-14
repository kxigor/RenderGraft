#pragma once

#include <dxgi.h>
#include <windows.h>

#include <expected>
#include <rgf/render/frame.hpp>
#include <system_error>

namespace rgf::render::dxgi {

[[nodiscard]] SurfaceSize BackBufferSize() noexcept;

[[nodiscard]] HWND OverlayWindow() noexcept;

[[nodiscard]] std::expected<void, std::error_code> DrawOverlayFrame(
    IDXGISwapChain* swapChain, FrameCallback onFrame) noexcept;

void ShutdownOverlay() noexcept;

}  // namespace rgf::render::dxgi
