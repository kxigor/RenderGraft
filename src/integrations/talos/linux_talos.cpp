#include <dlfcn.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <integrations/talos/module.hpp>
#include <integrations/talos/settings.hpp>
#include <integrations/talos/talos.hpp>
#include <integrations/talos/view.hpp>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <rgf/app/detour_guard.hpp>
#include <rgf/app/log.hpp>
#include <rgf/core/cast.hpp>
#include <rgf/hook/vmt_hook.hpp>
#include <rgf/render/vulkan/overlay.hpp>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

namespace integrations::talos {
namespace {

constexpr std::size_t kVmtHookCount{2};
using DestroySwapchainFn = PFN_vkDestroySwapchainKHR;
using QueuePresentFn = PFN_vkQueuePresentKHR;

struct Hooks {
  rgf::hook::VmtHook destroy;
  rgf::hook::VmtHook present;
  std::size_t enabled{};

  [[nodiscard]] std::array<rgf::hook::VmtHook*, kVmtHookCount>
  Entries() noexcept {
    return {&destroy, &present};
  }

  [[nodiscard]] std::expected<void, std::error_code> Enable() noexcept {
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
    return {};
  }

  [[nodiscard]] bool PresentEnabled() noexcept {
    return enabled == Entries().size();
  }
};

class Session {
 public:
  Session(Module module, Hooks hooks, rgf::render::vulkan::Overlay overlay)
      : kModule_{std::move(module)},
        hooks_{std::move(hooks)},
        overlay_{std::move(overlay)},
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

  static void VKAPI_CALL
  DestroySwapchain(VkDevice device, VkSwapchainKHR swapchain,
                   const VkAllocationCallbacks* allocator) noexcept;
  static VkResult VKAPI_CALL
  QueuePresent(VkQueue queue, const VkPresentInfoKHR* present) noexcept;

 private:
  [[nodiscard]] std::optional<VkSemaphore> Draw(
      const VkPresentInfoKHR& present) noexcept;
  void Clean() noexcept;
  void Fail(const std::error_code& error) noexcept;
  static void OverlayInput() noexcept;
  static void OverlayFrame() noexcept;

  const Module kModule_;
  Settings settings_;
  Hooks hooks_;
  rgf::render::vulkan::Overlay overlay_;
  const DestroySwapchainFn kDestroyOriginal_;
  const QueuePresentFn kPresentOriginal_;
  std::atomic<bool> stopping_{false};
  std::atomic<bool> cleaned_{false};
  std::atomic<std::uint64_t> presented_{0};
  std::atomic<std::uint64_t> rendered_{0};
  VkSwapchainKHR swapchain_{VK_NULL_HANDLE};
  mutable std::mutex failureMutex_;
  std::error_code failure_;
  std::error_code cleanupFailure_;
  std::mutex graphicsMutex_;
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
  constexpr std::chrono::milliseconds kCleanupPoll{50};
  for (unsigned poll{}; !cleaned_.load() && poll < kCleanupPolls; ++poll) {
    std::this_thread::sleep_for(kCleanupPoll);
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

void Session::OverlayInput() noexcept {}

void Session::OverlayFrame() noexcept {
  Session& session{*CurrentSession().load()};
  DrawStatus();
  DrawMenu(session.settings_);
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
  rgf::app::Logf("[rgf/talos] presented=%llu rendered=%llu\n",
                 static_cast<unsigned long long>(presented_.load()),
                 static_cast<unsigned long long>(rendered_.load()));
}

[[nodiscard]] std::expected<Hooks, std::error_code> CreateHooks(
    const Module& module) {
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
  return Hooks{.destroy = std::move(*destroy), .present = std::move(*present)};
}

[[nodiscard]] std::filesystem::path ResolveStopPath() {
  Dl_info info{};
  if (dladdr(rgf::core::PointerCast<const void*>(&Run), &info) != 0 &&
      info.dli_fname != nullptr && info.dli_fname[0] != '\0') {
    return std::filesystem::path{std::string{info.dli_fname} + ".stop"};
  }
  return std::filesystem::path{"/tmp/rgf_talos_" + std::to_string(getpid()) +
                               ".stop"};
}

[[nodiscard]] std::expected<void, std::error_code> WaitForStop(
    const Session& session, const std::filesystem::path& stopPath) {
  constexpr std::chrono::milliseconds kPoll{50};
  constexpr unsigned kReportTicks{40};
  std::error_code error;
  std::filesystem::remove(stopPath, error);
  unsigned tick{};
  for (;;) {
    std::this_thread::sleep_for(kPoll);
    if (session.UnloadRequested() || std::filesystem::exists(stopPath, error)) {
      std::filesystem::remove(stopPath, error);
      return {};
    }
    if (const auto kFailure{session.Failure()}) {
      return std::unexpected{kFailure};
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
  const auto kModule{Module::Locate()};
  if (!kModule) {
    return std::unexpected{kModule.error()};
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
                                         std::move(*overlay))};
  const std::filesystem::path kStopPath{ResolveStopPath()};
  auto result{session->Start()};
  if (result) {
    rgf::app::Logf("[rgf/talos] Vulkan hooked (stop file: %s)\n",
                   kStopPath.c_str());
    result = WaitForStop(*session, kStopPath);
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
