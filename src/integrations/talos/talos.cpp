#include <windows.h>

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <expected>
#include <integrations/talos/esp.hpp>
#include <integrations/talos/menu.hpp>
#include <integrations/talos/module.hpp>
#include <integrations/talos/scene.hpp>
#include <integrations/talos/talos.hpp>
#include <memory>
#include <mutex>
#include <new>
#include <rgf/app/detour_guard.hpp>
#include <rgf/app/log.hpp>
#include <rgf/hook/inline_hook.hpp>
#include <rgf/hook/vmt_hook.hpp>
#include <rgf/process/memory.hpp>
#include <rgf/render/vulkan/overlay.hpp>
#include <rgf/win/error.hpp>
#include <rgf/win/scoped_handle.hpp>
#include <rgf/win/window.hpp>
#include <string>
#include <utility>

namespace integrations::talos {
namespace {

constexpr std::size_t kVmtHookCount{2};
using DestroySwapchainFn = PFN_vkDestroySwapchainKHR;
using QueuePresentFn = PFN_vkQueuePresentKHR;

struct Hooks {
  rgf::hook::InlineHook input;
  rgf::hook::InlineHook scene;
  rgf::hook::VmtHook destroy;
  rgf::hook::VmtHook present;
  std::size_t enabled{};
  bool inputEnabled{};
  bool sceneEnabled{};

  [[nodiscard]] std::array<rgf::hook::VmtHook*, kVmtHookCount>
  Entries() noexcept {
    return {&destroy, &present};
  }

  [[nodiscard]] std::expected<void, std::error_code> Enable() noexcept {
    const auto kInput{input.Enable()};
    if (!kInput) {
      return kInput;
    }
    inputEnabled = true;
    const auto kScene{scene.Enable()};
    if (!kScene) {
      return kScene;
    }
    sceneEnabled = true;
    const auto kEntries{Entries()};
    while (enabled < kEntries.size()) {
      const auto kEnabled{kEntries.at(enabled)->Enable()};
      if (!kEnabled) {
        return kEnabled;
      }
      ++enabled;
    }
    return {};
  }

  [[nodiscard]] std::expected<void, std::error_code> Disable() noexcept {
    const auto kEntries{Entries()};
    while (enabled != 0) {
      const auto kDisabled{kEntries.at(enabled - 1)->Disable()};
      if (!kDisabled) {
        return kDisabled;
      }
      --enabled;
    }
    if (sceneEnabled) {
      const auto kScene{scene.Disable()};
      if (!kScene) {
        return kScene;
      }
      sceneEnabled = false;
    }
    if (inputEnabled) {
      const auto kInput{input.Disable()};
      if (!kInput) {
        return kInput;
      }
      inputEnabled = false;
    }
    return {};
  }

  [[nodiscard]] bool PresentEnabled() noexcept {
    return enabled == Entries().size();
  }
};

class Session {
 public:
  Session(Module module, Hooks hooks, rgf::render::vulkan::Overlay overlay,
          HWND window)
      : kModule_{std::move(module)},
        kWindow_{window},
        menu_{settings_, window},
        scene_{kModule_},
        hooks_{std::move(hooks)},
        overlay_{std::move(overlay)},
        kInputOriginal_{hooks_.input.Original<internal::InputMessageFn>()},
        kSceneOriginal_{hooks_.scene.Original<internal::Set2DProjectionFn>()},
        kDestroyOriginal_{hooks_.destroy.Original<PFN_vkDestroySwapchainKHR>()},
        kPresentOriginal_{hooks_.present.Original<PFN_vkQueuePresentKHR>()} {}

  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;
  ~Session() = default;

  [[nodiscard]] std::expected<void, std::error_code> Start();
  [[nodiscard]] std::expected<void, std::error_code> Stop();
  [[nodiscard]] std::error_code Failure() const;
  [[nodiscard]] bool UnloadRequested() const noexcept;
  void Report() const;

  static void InputMessage(const MSG* message,
                           std::int32_t background) noexcept;
  static void Set2DProjection(internal::Renderer* renderer) noexcept;
  static void VKAPI_CALL
  DestroySwapchain(VkDevice device, VkSwapchainKHR swapchain,
                   const VkAllocationCallbacks* allocator) noexcept;
  static VkResult VKAPI_CALL
  QueuePresent(VkQueue queue, const VkPresentInfoKHR* present) noexcept;

 private:
  [[nodiscard]] std::optional<VkSemaphore> Draw(
      const VkPresentInfoKHR& present) noexcept;
  void Clean() noexcept;
  void Capture(const internal::Renderer* renderer) noexcept;
  void Fail(const std::error_code& error) noexcept;
  static void OverlayInput() noexcept;
  static void OverlayFrame() noexcept;

  const Module kModule_;
  HWND__* const kWindow_;
  Settings settings_;
  Menu menu_;
  Scene scene_;
  Hooks hooks_;
  rgf::render::vulkan::Overlay overlay_;
  const internal::InputMessageFn kInputOriginal_;
  const internal::Set2DProjectionFn kSceneOriginal_;
  const DestroySwapchainFn kDestroyOriginal_;
  const QueuePresentFn kPresentOriginal_;
  std::atomic<bool> stopping_{false};
  std::atomic<bool> cleaned_{false};
  std::atomic<std::uint64_t> presented_{0};
  std::atomic<std::uint64_t> rendered_{0};
  std::atomic<std::uint64_t> captured_{0};
  std::atomic<std::uint64_t> sampled_{0};
  std::atomic<std::uintptr_t> world_{0};
  std::atomic<std::uintptr_t> renderer_{0};
  std::atomic<std::size_t> objects_{0};
  std::atomic<std::size_t> markers_{0};
  VkSwapchainKHR swapchain_{VK_NULL_HANDLE};
  mutable std::mutex failureMutex_;
  std::error_code failure_;
  std::error_code cleanupFailure_;
  std::mutex graphicsMutex_;
  std::mutex sceneMutex_;
  SceneFrame sceneFrame_;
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
  return hooks_.Enable();
}

std::expected<void, std::error_code> Session::Stop() {
  settings_.menu.store(false);
  stopping_.store(true);
  if (!hooks_.PresentEnabled()) {
    Clean();
  }
  constexpr unsigned kCleanupPolls{100};
  constexpr DWORD kCleanupPollMilliseconds{50};
  for (unsigned poll{}; !cleaned_.load() && poll < kCleanupPolls; ++poll) {
    Sleep(/*dwMilliseconds = */ kCleanupPollMilliseconds);
  }
  if (!cleaned_.load()) {
    return std::unexpected{std::make_error_code(std::errc::timed_out)};
  }
  {
    const std::scoped_lock kLock{failureMutex_};
    if (cleanupFailure_) {
      return std::unexpected{cleanupFailure_};
    }
  }
  const auto kDisabled{hooks_.Disable()};
  if (!kDisabled) {
    return kDisabled;
  }
  rgf::app::WaitForDetours();
  Session* expected{this};
  CurrentSession().compare_exchange_strong(expected, nullptr);
  return {};
}

void Session::InputMessage(const MSG* message,
                           std::int32_t background) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  if (!session.stopping_.load() && background == 0) {
    const auto kMessage{session.menu_.Message(*message)};
    if (!kMessage) {
      session.Fail(kMessage.error());
    }
    if (session.settings_.menu.load()) {
      const auto kCleared{session.kModule_.ClearInput()};
      if (!kCleared) {
        session.Fail(kCleared.error());
      }
      return;
    }
  }
  session.kInputOriginal_(message, background);
}

void Session::Set2DProjection(internal::Renderer* renderer) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  session.sampled_.fetch_add(1, std::memory_order_relaxed);
  if (!session.stopping_.load()) {
    session.Capture(renderer);
  }
  session.kSceneOriginal_(renderer);
}

void Session::Capture(const internal::Renderer* renderer) noexcept {
  if (!settings_.esp.load()) {
    return;
  }
  try {
    auto frame{scene_.Capture(renderer)};
    if (!frame) {
      Fail(frame.error());
      return;
    }
    if (!*frame) {
      return;
    }
    const SceneFrame& capture{**frame};
    world_.store(capture.world);
    renderer_.store(capture.renderer);
    objects_.store(capture.objects.size());
    captured_.fetch_add(1, std::memory_order_relaxed);
    const std::scoped_lock kLock{sceneMutex_};
    sceneFrame_ = std::move(**frame);
  } catch (const std::bad_alloc&) {
    Fail(std::make_error_code(std::errc::not_enough_memory));
  }
}

VkResult VKAPI_CALL
Session::QueuePresent(VkQueue queue, const VkPresentInfoKHR* present) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  const std::scoped_lock kLock{session.graphicsMutex_};
  session.presented_.fetch_add(1, std::memory_order_relaxed);
  if (session.stopping_.load()) {
    session.Clean();
  } else if (queue == session.kModule_.Device().queue && present != nullptr) {
    const auto kComplete{session.Draw(*present)};
    if (kComplete) {
      VkPresentInfoKHR adjusted{*present};
      adjusted.waitSemaphoreCount = 1;
      adjusted.pWaitSemaphores = &*kComplete;
      return session.kPresentOriginal_(queue, &adjusted);
    }
  }
  return session.kPresentOriginal_(queue, present);
}

void VKAPI_CALL
Session::DestroySwapchain(VkDevice device, VkSwapchainKHR swapchain,
                          const VkAllocationCallbacks* allocator) noexcept {
  const rgf::app::DetourGuard kGuard{};
  Session& session{*CurrentSession().load()};
  const std::scoped_lock kLock{session.graphicsMutex_};
  if (device == session.kModule_.Device().device &&
      swapchain == session.swapchain_) {
    const auto kReset{session.overlay_.Reset()};
    if (!kReset) {
      session.Fail(kReset.error());
    } else {
      session.swapchain_ = VK_NULL_HANDLE;
    }
  }
  session.kDestroyOriginal_(device, swapchain, allocator);
}

std::optional<VkSemaphore> Session::Draw(
    const VkPresentInfoKHR& present) noexcept {
  try {
    const auto kFrame{kModule_.Frame(present)};
    if (!kFrame) {
      Fail(kFrame.error());
      return std::nullopt;
    }
    swapchain_ = kFrame->surface.swapchain;
    const auto kDraw{
        overlay_.Draw(*kFrame, &Session::OverlayInput, &Session::OverlayFrame)};
    if (!kDraw) {
      Fail(kDraw.error());
      return std::nullopt;
    }
    if (*kDraw) {
      rendered_.fetch_add(1, std::memory_order_relaxed);
    }
    return *kDraw;
  } catch (const std::bad_alloc&) {
    Fail(std::make_error_code(std::errc::not_enough_memory));
    return std::nullopt;
  }
}

void Session::Clean() noexcept {
  if (cleaned_.load()) {
    return;
  }
  const auto kReset{overlay_.Reset()};
  if (!kReset) {
    const std::scoped_lock kLock{failureMutex_};
    cleanupFailure_ = kReset.error();
  } else {
    swapchain_ = VK_NULL_HANDLE;
  }
  cleaned_.store(true);
}

void Session::OverlayInput() noexcept {
  CurrentSession().load()->menu_.Input();
}

void Session::OverlayFrame() noexcept {
  Session& session{*CurrentSession().load()};
  {
    const std::scoped_lock kLock{session.sceneMutex_};
    session.markers_.store(
        session.settings_.esp.load() ? DrawEsp(session.sceneFrame_) : 0);
  }
  session.menu_.Draw();
}

void Session::Fail(const std::error_code& error) noexcept {
  const std::scoped_lock kLock{failureMutex_};
  if (!failure_) {
    failure_ = error;
    rgf::app::LogFailure("Talos frame", error);
  }
}

std::error_code Session::Failure() const {
  const std::scoped_lock kLock{failureMutex_};
  return failure_;
}

bool Session::UnloadRequested() const noexcept {
  return settings_.unload.load();
}

void Session::Report() const {
  rgf::app::Logf(
      "[rgf/talos] present=%llu overlay=%llu capture=%llu sampled=%llu "
      "world=%p renderer=%p "
      "objects=%lu markers=%lu menu=%u esp=%u\n",
      static_cast<unsigned long long>(presented_.load()),
      static_cast<unsigned long long>(rendered_.load()),
      static_cast<unsigned long long>(captured_.load()),
      static_cast<unsigned long long>(sampled_.load()),
      std::bit_cast<const void*>(world_.load()),
      std::bit_cast<const void*>(renderer_.load()),
      static_cast<unsigned long>(objects_.load()),
      static_cast<unsigned long>(markers_.load()),
      static_cast<unsigned>(settings_.menu.load()),
      static_cast<unsigned>(settings_.esp.load()));
}

[[nodiscard]] std::expected<Hooks, std::error_code> CreateHooks(
    const Module& module) {
  auto input{rgf::hook::InlineHook::Create(module.InputMessage(),
                                           &Session::InputMessage)};
  if (!input) {
    return std::unexpected{input.error()};
  }
  auto scene{rgf::hook::InlineHook::Create(module.Set2DProjection(),
                                           &Session::Set2DProjection)};
  if (!scene) {
    return std::unexpected{scene.error()};
  }
  auto destroy{rgf::hook::VmtHook::Create(module.DestroySwapchainTable(), 0)};
  if (!destroy) {
    return std::unexpected{destroy.error()};
  }
  const auto kDestroy{destroy->SetDetour(&Session::DestroySwapchain)};
  if (!kDestroy) {
    return std::unexpected{kDestroy.error()};
  }
  auto present{rgf::hook::VmtHook::Create(module.PresentTable(), 0)};
  if (!present) {
    return std::unexpected{present.error()};
  }
  const auto kPresent{present->SetDetour(&Session::QueuePresent)};
  if (!kPresent) {
    return std::unexpected{kPresent.error()};
  }
  return Hooks{.input = std::move(*input),
               .scene = std::move(*scene),
               .destroy = std::move(*destroy),
               .present = std::move(*present)};
}

[[nodiscard]] std::expected<rgf::win::ScopedHandle, std::error_code>
CreateStop() {
  const std::wstring kName{std::wstring{L"Local\\RenderGraft.Talos.Stop."} +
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

[[nodiscard]] std::expected<void, std::error_code> WaitForStop(
    const Session& session, HANDLE event, HWND window) {
  constexpr DWORD kPollMilliseconds{20};
  constexpr unsigned kReportTicks{100};
  unsigned tick{};
  for (;;) {
    const DWORD kWait{WaitForSingleObject(
        /*hHandle = */ event, /*dwMilliseconds = */ kPollMilliseconds)};
    if (kWait == WAIT_FAILED) {
      return std::unexpected{rgf::win::LastError()};
    }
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
  rgf::app::LogFailure("removing Talos hooks", error);
  throw std::system_error{error, "Talos hooks remain installed"};
}

}  // namespace

std::expected<void, std::error_code> Run() {
  auto stop{CreateStop()};
  if (!stop) {
    return std::unexpected{stop.error()};
  }
  const auto kModule{Module::Locate()};
  if (!kModule) {
    return std::unexpected{kModule.error()};
  }
  const auto kWindow{rgf::win::FindVisibleUnownedWindow(GetCurrentProcessId())};
  if (!kWindow) {
    return std::unexpected{kWindow.error()};
  }
  auto overlay{rgf::render::vulkan::Overlay::Bind(kModule->Device())};
  if (!overlay) {
    return std::unexpected{overlay.error()};
  }
  auto hooks{CreateHooks(*kModule)};
  if (!hooks) {
    return std::unexpected{hooks.error()};
  }
  auto session{std::make_unique<Session>(*kModule, std::move(*hooks),
                                         std::move(*overlay), *kWindow)};
  auto result{session->Start()};
  if (result) {
    rgf::app::Log(
        "[rgf/talos] Vulkan, world rendering and input hooked; Insert menu, "
        "End unload\n");
    result = WaitForStop(*session, stop->Get(), *kWindow);
  }
  const auto kStopped{session->Stop()};
  if (!kStopped) {
    Retain(std::move(session), kStopped.error());
  }
  session->Report();
  rgf::app::Log("[rgf/talos] GPU resources released, hooks removed\n");
  return result;
}

}  // namespace integrations::talos
