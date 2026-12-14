#pragma once

#include <windows.h>

namespace integrations::fc3::menu {

[[nodiscard]] bool HandleMessage(HWND window, UINT message, WPARAM wParam,
                                 LPARAM lParam) noexcept;

}  // namespace integrations::fc3::menu
