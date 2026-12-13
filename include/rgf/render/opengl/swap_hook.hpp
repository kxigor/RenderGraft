#pragma once

#include <windows.h>

#include <expected>
#include <rgf/hook/inline_hook.hpp>
#include <system_error>

namespace rgf::render::opengl {

using SwapBuffersFn = BOOL(WINAPI*)(HDC);

[[nodiscard]] std::expected<hook::InlineHook, std::error_code> CreateSwapHook(
    SwapBuffersFn detour) noexcept;

}  // namespace rgf::render::opengl
