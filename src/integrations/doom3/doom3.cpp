#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <expected>
#include <integrations/doom3/doom3.hpp>
#include <integrations/doom3/esp.hpp>
#include <integrations/doom3/internal/layout.hpp>
#include <integrations/doom3/menu.hpp>
#include <integrations/doom3/module.hpp>
#include <integrations/doom3/scene.hpp>
#include <integrations/doom3/settings.hpp>
#include <integrations/doom3/world.hpp>
#include <memory>
#include <mutex>
#include <new>
#include <rgf/app/detour_guard.hpp>
#include <rgf/app/log.hpp>
#include <rgf/core/cast.hpp>
#include <rgf/hook/inline_hook.hpp>
#include <rgf/render/opengl/overlay.hpp>
#include <rgf/render/opengl/swap_hook.hpp>
#include <rgf/win/error.hpp>
#include <rgf/win/scoped_handle.hpp>
#include <rgf/win/window.hpp>
#include <string>
#include <system_error>
#include <utility>

namespace integrations::doom3 {
namespace {

using internal::Actor;
using internal::Angles;
using internal::DrawGameFn;
using internal::UpdateDeltaViewAnglesFn;
using internal::UpdateViewAnglesFn;
using rgf::render::opengl::SwapBuffersFn;

struct Hooks {
  rgf::hook::InlineHook view;
  rgf::hook::InlineHook delta;
  rgf::hook::InlineHook draw;
  rgf::hook::InlineHook swap;

  [[nodiscard]] std::expected<void, std::error_code> Enable() {
    const std::array kHooks{&delta, &view, &draw, &swap};
    for (auto* item : kHooks) {
      const auto kEnabled{item->Enable()};
      if (!kEnabled) {
        return kEnabled;
      }
    }
    return {};
  }

  [[nodiscard]] std::expected<void, std::error_code> Disable() {
    std::error_code failure;
    const std::array kHooks{&view, &delta, &draw, &swap};
    for (auto* item : kHooks) {
      const auto kDisabled{item->Disable()};
      if (!kDisabled && !failure) {
        failure = kDisabled.error();
      }
    }
    return failure ? std::unexpected{failure}
                   : std::expected<void, std::error_code>{};
  }
};

[[nodiscard]] Actor*& UpdatingPlayer() noexcept {
  static thread_local Actor* player{};
  return player;
}

class PlayerUpdate {
 public:
  explicit PlayerUpdate(Actor* player) noexcept
      : kPrevious_{std::exchange(UpdatingPlayer(), player)} {}
  PlayerUpdate(const PlayerUpdate&) = delete;
  PlayerUpdate& operator=(const PlayerUpdate&) = delete;
  PlayerUpdate(PlayerUpdate&&) = delete;
  PlayerUpdate& operator=(PlayerUpdate&&) = delete;
  ~PlayerUpdate() { UpdatingPlayer() = kPrevious_; }

 private:
  Actor* const kPrevious_;
};

class Session {
 public:
  Session(Module module, Hooks hooks, HWND window)
      : kModule_{std::move(module)},
        kWindow_{window},
        world_{kModule_, window, settings_},
        menu_{settings_},
        overlay_{window},
        hooks_{std::move(hooks)},
        kViewOriginal_{hooks_.view.Original<UpdateViewAnglesFn>()},
        kDeltaOriginal_{hooks_.delta.Original<UpdateDeltaViewAnglesFn>()},
        kDrawOriginal_{hooks_.draw.Original<DrawGameFn>()},
        kSwapOriginal_{hooks_.swap.Original<SwapBuffersFn>()} {}

  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;
  ~Session() = default;

  [[nodiscard]] std::expected<void, std::error_code> Start();
  [[nodiscard]] std::expected<void, std::error_code> Stop();
  [[nodiscard]] std::error_code Failure() const;
  [[nodiscard]] bool UnloadRequested() const noexcept;
  void ObserveFocus() noexcept;
  void Report() const;

  static void RGF_ENGINE_CALL UpdateView(Actor* player,
                                         std::uintptr_t reserved) noexcept;
  static void RGF_ENGINE_CALL UpdateDelta(Actor* player,
                                          std::uintptr_t reserved,
                                          const Angles* angles) noexcept;
  static bool RGF_ENGINE_CALL DrawGame(std::uintptr_t game,
                                       std::uintptr_t reserved,
                                       std::int32_t client) noexcept;
  static BOOL WINAPI Swap(HDC device) noexcept;

 private:
  void Update(Actor* player) noexcept;
  void Capture(std::int32_t client) noexcept;
  void Present(HDC device) noexcept;
  void Fail(const std::error_code& error) noexcept;
  static void OverlayInput() noexcept;
  static void OverlayFrame() noexcept;

  const Module kModule_;
  HWND__* const kWindow_;
  Settings settings_;
  World world_;
  Menu menu_;
  rgf::render::opengl::Overlay overlay_;
  Hooks hooks_;
  const UpdateViewAnglesFn kViewOriginal_;
  const UpdateDeltaViewAnglesFn kDeltaOriginal_;
  const DrawGameFn kDrawOriginal_;
  const SwapBuffersFn kSwapOriginal_;
  std::atomic<bool> stopping_{false};
  std::atomic<std::uint64_t> frames_{0};
  std::atomic<std::uint64_t> corrections_{0};
  mutable std::mutex mutex_;
  FrameStats stats_{};
  std::error_code failure_;
  mutable std::mutex sceneMutex_;
  SceneFrame scene_;
  std::atomic<std::uint64_t> rendered_{0};
  std::atomic<std::size_t> entities_{0};
  std::atomic<std::size_t> boxes_{0};
};

[[nodiscard]] std::atomic<Session*>& CurrentSession() noexcept {
  static std::atomic<Session*> session{};
  return session;
}

std::expected<void, std::error_code> Session::Start() {
  Session* previous{};
  if (!CurrentSession().compare_exchange_strong(previous, this)) {
    return std::unexpected{
        std::make_error_code(std::errc::device_or_resource_busy)};
  }
  const auto kHooks{hooks_.Enable()};
  if (!kHooks) {
    return kHooks;
  }
  rgf::app::Log("[rgf/doom3] camera, game Draw and SwapBuffers hooked\n");
  return {};
}

std::expected<void, std::error_code> Session::Stop() {
  stopping_.store(true);
  const auto kDisabled{hooks_.Disable()};
  if (!kDisabled) {
    return kDisabled;
  }
  rgf::app::WaitForDetours();
  kModule_.InhibitInput(false);
  settings_.menu.store(false);
  const auto kReset{overlay_.Reset()};
  if (!kReset) {
    return kReset;
  }
  Session* expected{this};
  CurrentSession().compare_exchange_strong(expected, nullptr);
  return {};
}

void RGF_ENGINE_CALL Session::UpdateView(Actor* player,
                                         std::uintptr_t reserved) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  const PlayerUpdate kUpdate{player};
  session.frames_.fetch_add(1, std::memory_order_relaxed);
  session.kViewOriginal_(player, reserved);
}

bool RGF_ENGINE_CALL Session::DrawGame(std::uintptr_t game,
                                       std::uintptr_t reserved,
                                       std::int32_t client) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  if (!session.stopping_.load()) {
    session.kModule_.InhibitInput(session.settings_.menu.load() &&
                                  GetForegroundWindow() == session.kWindow_);
  }
  const bool kDrawn{session.kDrawOriginal_(game, reserved, client)};
  if (!session.stopping_.load() && kDrawn) {
    session.Capture(client);
  }
  return kDrawn;
}

BOOL WINAPI Session::Swap(HDC device) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  if (!session.stopping_.load()) {
    session.Present(device);
  }
  return session.kSwapOriginal_(device);
}

void Session::Capture(std::int32_t client) noexcept {
  try {
    auto frame{settings_.esp.load()
                   ? CaptureScene(kModule_, client)
                   : std::expected<SceneFrame, std::error_code>{SceneFrame{}}};
    if (!frame) {
      Fail(frame.error());
      return;
    }
    entities_.store(frame->entities.size());
    const std::scoped_lock kLock{sceneMutex_};
    scene_ = std::move(*frame);
  } catch (const std::bad_alloc&) {
    Fail(std::make_error_code(std::errc::not_enough_memory));
  }
}

void Session::Present(HDC device) noexcept {
  try {
    const auto kFrame{
        overlay_.Draw(device, &Session::OverlayInput, &Session::OverlayFrame)};
    if (!kFrame) {
      Fail(kFrame.error());
    }
  } catch (const std::bad_alloc&) {
    Fail(std::make_error_code(std::errc::not_enough_memory));
  }
}

void Session::OverlayInput() noexcept {
  Session& session{*CurrentSession().load()};
  const auto kInput{session.kModule_.Input(session.kWindow_)};
  if (!kInput) {
    session.Fail(kInput.error());
    return;
  }
  session.menu_.Input(*kInput);
}

void Session::OverlayFrame() noexcept {
  Session& session{*CurrentSession().load()};
  try {
    const std::scoped_lock kLock{session.sceneMutex_};
    session.boxes_.store(session.settings_.esp.load() ? DrawEsp(session.scene_)
                                                      : 0);
  } catch (const std::bad_alloc&) {
    session.Fail(std::make_error_code(std::errc::not_enough_memory));
  }
  session.menu_.Draw();
  session.rendered_.fetch_add(1, std::memory_order_relaxed);
}

void Session::Fail(const std::error_code& error) noexcept {
  const std::scoped_lock kLock{mutex_};
  if (!failure_) {
    failure_ = error;
    rgf::app::LogFailure("Doom 3 frame", error);
  }
  stopping_.store(true);
}

void RGF_ENGINE_CALL Session::UpdateDelta(Actor* player,
                                          std::uintptr_t reserved,
                                          const Angles* angles) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  const std::uintptr_t kView{rgf::core::PointerCast<std::uintptr_t>(player) +
                             internal::kViewAnglesOffset};
  if (!session.stopping_.load() && UpdatingPlayer() == player &&
      rgf::core::PointerCast<std::uintptr_t>(angles) == kView) {
    session.Update(player);
  }
  session.kDeltaOriginal_(player, reserved, angles);
}

void Session::Update(Actor* player) noexcept {
  const auto kResult{world_.Update(player)};
  const std::scoped_lock kLock{mutex_};
  if (!kResult) {
    if (!failure_) {
      failure_ = kResult.error();
    }
    stopping_.store(true);
    return;
  }
  stats_ = *kResult;
  if (stats_.corrected) {
    corrections_.fetch_add(1, std::memory_order_relaxed);
  }
}

std::error_code Session::Failure() const {
  const std::scoped_lock kLock{mutex_};
  return failure_;
}

bool Session::UnloadRequested() const noexcept {
  return settings_.unload.load();
}

void Session::ObserveFocus() noexcept {
  if (GetForegroundWindow() != kWindow_) {
    settings_.menu.store(false);
  }
}

void Session::Report() const {
  FrameStats stats{};
  {
    const std::scoped_lock kLock{mutex_};
    stats = stats_;
  }
  rgf::app::Logf(
      "[rgf/doom3] frames=%llu corrections=%llu player=%08lx mouse4=%u "
      "candidates=%lu visible=%lu target=%lu\n",
      static_cast<unsigned long long>(frames_.load()),
      static_cast<unsigned long long>(corrections_.load()),
      static_cast<unsigned long>(stats.player),
      static_cast<unsigned>(stats.held),
      static_cast<unsigned long>(stats.candidates),
      static_cast<unsigned long>(stats.visible),
      static_cast<unsigned long>(stats.target));
  rgf::app::Logf(
      "[rgf/doom3] overlay=%llu entities=%lu boxes=%lu menu=%u esp=%u "
      "aim=%u cone=%.0f\n",
      static_cast<unsigned long long>(rendered_.load()),
      static_cast<unsigned long>(entities_.load()),
      static_cast<unsigned long>(boxes_.load()),
      static_cast<unsigned>(settings_.menu.load()),
      static_cast<unsigned>(settings_.esp.load()),
      static_cast<unsigned>(settings_.aim.load()),
      static_cast<double>(settings_.aimCone.load()));
}

[[nodiscard]] std::expected<rgf::win::ScopedHandle, std::error_code>
CreateStop() {
  const std::wstring kName{std::wstring{L"Local\\RenderGraft.Doom3.Stop."} +
                           std::to_wstring(GetCurrentProcessId())};
  rgf::win::ScopedHandle event{CreateEventW(
      /*lpEventAttributes = */ nullptr, /*bManualReset = */ TRUE,
      /*bInitialState = */ FALSE, /*lpName = */ kName.c_str())};
  if (!event) {
    return std::unexpected{rgf::win::LastError()};
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    return std::unexpected{
        std::error_code{ERROR_ALREADY_EXISTS, std::system_category()}};
  }
  return event;
}

[[nodiscard]] std::expected<void, std::error_code> WaitForStop(Session& session,
                                                               HANDLE event,
                                                               HWND window) {
  constexpr DWORD kPollMilliseconds{20};
  constexpr unsigned kReportTicks{100};
  unsigned tick{};
  for (;;) {
    const DWORD kWait{
        WaitForSingleObject(/*hHandle = */ event,
                            /*dwMilliseconds = */ kPollMilliseconds)};
    if (kWait == WAIT_FAILED) {
      return std::unexpected{rgf::win::LastError()};
    }
    session.ObserveFocus();
    if (kWait == WAIT_OBJECT_0 || session.UnloadRequested()) {
      return {};
    }
    if (const auto kFailure{session.Failure()}) {
      return std::unexpected{kFailure};
    }
    if (GetForegroundWindow() == window && GetAsyncKeyState(VK_END) < 0) {
      return {};
    }
    if (++tick == kReportTicks) {
      session.Report();
      tick = 0;
    }
  }
}

[[noreturn]] void Retain(std::unique_ptr<Session> session,
                         const std::error_code& error) {
  static std::unique_ptr<Session> retained;
  retained = std::move(session);
  rgf::app::LogFailure("removing Doom 3 hooks", error);
  throw std::system_error{error, "Doom 3 hooks remain installed"};
}

[[nodiscard]] std::expected<Hooks, std::error_code> CreateHooks(
    const Module& module) {
  auto view{rgf::hook::InlineHook::Create(module.UpdateViewAngles(),
                                          &Session::UpdateView)};
  if (!view) {
    return std::unexpected{view.error()};
  }
  auto delta{rgf::hook::InlineHook::Create(module.UpdateDeltaViewAngles(),
                                           &Session::UpdateDelta)};
  if (!delta) {
    return std::unexpected{delta.error()};
  }
  auto draw{
      rgf::hook::InlineHook::Create(module.DrawGame(), &Session::DrawGame)};
  if (!draw) {
    return std::unexpected{draw.error()};
  }
  auto swap{rgf::render::opengl::CreateSwapHook(&Session::Swap)};
  if (!swap) {
    return std::unexpected{swap.error()};
  }
  return Hooks{.view = std::move(*view),
               .delta = std::move(*delta),
               .draw = std::move(*draw),
               .swap = std::move(*swap)};
}

}  // namespace

std::expected<void, std::error_code> Run() {
  auto stop{CreateStop()};
  if (!stop) {
    return std::unexpected{stop.error()};
  }
  auto module{Module::Locate()};
  if (!module) {
    return std::unexpected{module.error()};
  }
  const auto kWindow{rgf::win::FindVisibleUnownedWindow(GetCurrentProcessId())};
  if (!kWindow) {
    return std::unexpected{kWindow.error()};
  }
  auto hooks{CreateHooks(*module)};
  if (!hooks) {
    return std::unexpected{hooks.error()};
  }
  auto session{std::make_unique<Session>(std::move(*module), std::move(*hooks),
                                         *kWindow)};
  auto result{session->Start()};
  if (result) {
    rgf::app::Log("[rgf/doom3] active, Mouse4 aim, Insert menu, End unload\n");
    result = WaitForStop(*session, stop->Get(), *kWindow);
  }
  const auto kStopped{session->Stop()};
  if (!kStopped) {
    Retain(std::move(session), kStopped.error());
  }
  session->Report();
  rgf::app::Log("[rgf/doom3] hooks removed\n");
  return result;
}

}  // namespace integrations::doom3
