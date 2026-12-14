#include <windows.h>

#include <atomic>
#include <exception>
#include <expected>
#include <integrations/fc3/game.hpp>
#include <integrations/fc3/menu.hpp>
#include <integrations/fc3/session.hpp>
#include <integrations/fc3/settings.hpp>
#include <rgf/app/detour_guard.hpp>
#include <rgf/app/log.hpp>
#include <rgf/app/scoped_hooks.hpp>
#include <rgf/hook/hook.hpp>
#include <rgf/hook/vmt_hook.hpp>
#include <rgf/hook/vtable.hpp>
#include <rgf/hook/wnd_proc_hook.hpp>
#include <rgf/render/dxgi/overlay.hpp>
#include <rgf/render/dxgi/present_hook.hpp>
#include <rgf/render/dxgi/probe.hpp>
#include <rgf/win/scoped_handle.hpp>
#include <system_error>

#include "internal/fault_logger.hpp"

namespace integrations::fc3::session {

namespace {

constexpr DWORD kWindowPollMilliseconds{50};
constexpr int kWindowPollTicks{200};

[[nodiscard]] std::atomic<Game*>& CurrentGame() noexcept {
  static std::atomic<Game*> game{nullptr};
  return game;
}

[[nodiscard]] HANDLE UnloadEvent() noexcept {
  static const rgf::win::ScopedHandle kEvent{CreateEventW(
      /*lpEventAttributes = */ nullptr,
      /*bManualReset      = */ TRUE,
      /*bInitialState     = */ FALSE,
      /*lpName            = */ nullptr)};

  return kEvent.Get();
}

[[nodiscard]] WNDPROC& OriginalWndProc() noexcept {
  static WNDPROC original{nullptr};
  return original;
}

class InputBinding {
 public:
  explicit InputBinding(const rgf::hook::Hook& hook) noexcept {
    OriginalWndProc() = hook.Original<WNDPROC>();
  }

  InputBinding(const InputBinding&) = delete;
  InputBinding& operator=(const InputBinding&) = delete;

  InputBinding(InputBinding&&) = delete;
  InputBinding& operator=(InputBinding&&) = delete;

  ~InputBinding() { OriginalWndProc() = nullptr; }
};

LRESULT __stdcall WndProcDetour(HWND window, UINT message, WPARAM wParam,
                                LPARAM lParam) {
  const rgf::app::DetourGuard kInside{};

  if (menu::HandleMessage(window, message, wParam, lParam)) {
    return TRUE;
  }

  WNDPROC original{OriginalWndProc()};
  if (original == nullptr) {
    return DefWindowProcW(window, message, wParam, lParam);
  }

  return CallWindowProcW(
      /*lpPrevWndFunc = */ original,
      /*hWnd          = */ window,
      /*Msg           = */ message,
      /*wParam        = */ wParam,
      /*lParam        = */ lParam);
}

void DrawOverlay() noexcept {
  menu::Draw();

  Game* game{CurrentGame().load()};
  if (game != nullptr) {
    game->OnFrame(rgf::render::dxgi::BackBufferSize);
  }
}

HRESULT __stdcall PresentDetour(IDXGISwapChain* swapChain, UINT syncInterval,
                                UINT flags) {
  const rgf::app::DetourGuard kInside{};

  const std::expected<void, std::error_code> kDrawn{
      rgf::render::dxgi::DrawOverlayFrame(swapChain, &DrawOverlay)};
  if (!kDrawn) {
    static bool reported{false};
    if (!reported) {
      reported = true;
      rgf::app::LogFailure("drawing the overlay", kDrawn.error());
    }
  }

  if (settings::Current().unloadRequested) {
    SetEvent(
        /*hEvent = */ UnloadEvent());
  }

  rgf::render::dxgi::PresentFn original{rgf::render::dxgi::OriginalPresent()};
  if (original == nullptr) {
    return E_FAIL;
  }

  return original(swapChain, syncInterval, flags);
}

void LogAttached(const Game& game) {
  rgf::app::Logf("[rgf] attached to %s\n", game.Name());
}

void LogTable(const rgf::hook::Vtable& table) {
  rgf::app::Logf("[rgf] vtable at %p, Present at %p\n",
                 static_cast<const void*>(table.Get()),
                 table.At(rgf::render::dxgi::kPresentSlot));
}

void RunUntilUnload() {
  rgf::app::Log("[rgf] running\n");
  WaitForSingleObject(
      /*hHandle        = */ UnloadEvent(),
      /*dwMilliseconds = */ INFINITE);
  rgf::app::Log("[rgf] unload requested\n");
}

[[nodiscard]] HWND WaitForOverlayWindow() noexcept {
  for (int tick{0}; tick < kWindowPollTicks; ++tick) {
    HWND window{rgf::render::dxgi::OverlayWindow()};
    if (window != nullptr) {
      return window;
    }
    Sleep(
        /*dwMilliseconds = */ kWindowPollMilliseconds);
  }

  return nullptr;
}

void AddInputHook(rgf::app::ScopedHooks& hooks) {
  HWND window{WaitForOverlayWindow()};
  if (window == nullptr) {
    rgf::app::Log("[rgf] no overlay window, input not hooked\n");
    return;
  }

  hooks.Add<InputBinding>(rgf::hook::WndProcHook::CreateDynamic(window),
                          &WndProcDetour, "input");
}

void RunSession(Game& game) {
  const std::expected<rgf::hook::Vtable, std::error_code> kTable{
      rgf::render::dxgi::ProbeSwapChainVtable()};
  if (!kTable) {
    rgf::app::LogFailure("probing the swap chain vtable", kTable.error());
    return;
  }
  LogTable(*kTable);

  rgf::app::ScopedHooks hooks;
  if (!hooks.Add<rgf::render::dxgi::PresentBinding>(
          rgf::hook::VmtHook::Create(*kTable, rgf::render::dxgi::kPresentSlot),
          &PresentDetour, "Present")) {
    return;
  }

  game.InstallHooks(hooks);
  AddInputHook(hooks);

  RunUntilUnload();
}

}  // namespace

void Run(Game& game) noexcept {
  LogAttached(game);
  CurrentGame().store(&game);

  {
    const FaultLogger kFaults{};
    try {
      RunSession(game);
    } catch (const std::exception& error) {
      rgf::app::Logf("[rgf] session failed: %s\n", error.what());
    } catch (...) {
      rgf::app::Log("[rgf] session failed with an unknown exception\n");
    }
  }

  rgf::app::WaitForDetours();
  CurrentGame().store(nullptr);
  rgf::render::dxgi::ShutdownOverlay();
  rgf::app::Log("[rgf] session stopped\n");
}

}  // namespace integrations::fc3::session
