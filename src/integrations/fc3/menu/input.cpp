#include <imgui.h>
#include <imgui_impl_win32.h>
#include <windows.h>

#include <integrations/fc3/menu/input.hpp>
#include <integrations/fc3/settings.hpp>

// NOLINTNEXTLINE(readability-identifier-naming)
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd,
                                                             UINT msg,
                                                             WPARAM wParam,
                                                             LPARAM lParam);

namespace integrations::fc3::menu {

namespace {

constexpr WPARAM kToggleKey{VK_INSERT};

[[nodiscard]] bool IsInput(UINT message) noexcept {
  switch (message) {
    case WM_MOUSEMOVE:
    case WM_NCMOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_MBUTTONDBLCLK:
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP:
    case WM_XBUTTONDBLCLK:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_CHAR:
    case WM_SETCURSOR:
    case WM_INPUT:
      return true;
    default:
      return false;
  }
}

}  // namespace

bool HandleMessage(HWND window, UINT message, WPARAM wParam,
                   LPARAM lParam) noexcept {
  rgf::config::Settings& settings{rgf::config::Current()};

  if (message == WM_KEYDOWN && wParam == kToggleKey) {
    settings.menuVisible = !settings.menuVisible;
    return true;
  }

  static_cast<void>(
      ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam));

  return settings.menuVisible && IsInput(message);
}

}  // namespace integrations::fc3::menu
