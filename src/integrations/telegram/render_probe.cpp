#include <windows.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <expected>
#include <integrations/telegram/avatar_hook.hpp>
#include <integrations/telegram/message_render_hook.hpp>
#include <integrations/telegram/raster_marker.hpp>
#include <integrations/telegram/render_probe.hpp>
#include <integrations/telegram/render_target.hpp>
#include <memory>
#include <new>
#include <rgf/win/window.hpp>
#include <rgf/win/window_dispatch.hpp>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <utility>

namespace integrations::telegram {

namespace {

[[nodiscard]] std::expected<std::unique_ptr<MessageRenderHook>, std::error_code>
CreateMessageHook(const RenderTarget& target, DWORD guiThread,
                  MessageSenderFilter filter) {
  return MessageRenderHook::Create(
      target.MessageTable(), target.PaintEngine(), target.RasterTable(),
      guiThread,
      [filter](const MessageInfo& message,
               const rgf::render::qt::RasterCanvas& canvas,
               const rgf::render::qt::internal::RectF& bounds) noexcept {
        if (!filter.Matches(message)) {
          return false;
        }
        DrawRasterMarker(canvas, bounds);
        return true;
      });
}

[[nodiscard]] std::expected<std::unique_ptr<AvatarHook>, std::error_code>
CreateAvatarHook(const RenderTarget& target, DWORD guiThread,
                 MessageSenderFilter filter) {
  const std::array kHistoryTables{target.HistoryTable(),
                                  target.TopicHistoryTable()};
  return AvatarHook::Create(
      kHistoryTables, target.UserpicPaint(), target.RasterTable(), guiThread,
      [filter](std::uint64_t owner, const rgf::render::qt::RasterCanvas& canvas,
               const rgf::render::qt::internal::RectF& bounds) noexcept {
        if (!filter.Matches(owner)) {
          return false;
        }
        DrawRasterMarker(canvas, bounds);
        return true;
      });
}

class RenderProbe {
 public:
  RenderProbe(RenderTarget target, HWND window, ReportCallback report,
              std::unique_ptr<MessageRenderHook> renderHook,
              std::unique_ptr<AvatarHook> avatarHook) noexcept
      : kTarget_{target},
        kWindow_{window},
        kReport_{report},
        kRenderHook_{std::move(renderHook)},
        kAvatarHook_{std::move(avatarHook)} {}

  RenderProbe(const RenderProbe&) = delete;
  RenderProbe& operator=(const RenderProbe&) = delete;
  RenderProbe(RenderProbe&&) = delete;
  RenderProbe& operator=(RenderProbe&&) = delete;

  ~RenderProbe() = default;

  [[nodiscard]] static std::expected<std::unique_ptr<RenderProbe>,
                                     std::error_code>
  Create(MessageSenderFilter filter, ReportCallback report);
  [[nodiscard]] std::expected<void, std::error_code> Start();
  [[nodiscard]] std::expected<void, std::error_code> Stop();
  [[nodiscard]] bool CanRelease() const noexcept;
  [[nodiscard]] bool DispatchCompleted() const noexcept;
  [[nodiscard]] const char* FailureStep() const noexcept;
  void Report() const noexcept;
  void ReportFailure(const std::error_code& error, const char* step,
                     const std::error_code& cleanupError, bool retained) const;

 private:
  [[nodiscard]] static std::atomic<RenderProbe*>& DispatchTarget() noexcept;
  [[nodiscard]] static RenderProbe& CurrentDispatch() noexcept;
  [[nodiscard]] std::expected<void, std::error_code> Dispatch(
      rgf::win::WindowCallback callback);
  [[nodiscard]] static std::error_code Install() noexcept;
  [[nodiscard]] static std::error_code Remove() noexcept;
  void RequestRepaint() noexcept;

  const RenderTarget kTarget_;
  HWND__* const kWindow_;
  const ReportCallback kReport_;
  const std::unique_ptr<MessageRenderHook> kRenderHook_;
  const std::unique_ptr<AvatarHook> kAvatarHook_;
  std::error_code dispatchError_;
  std::error_code hookError_;
  std::error_code repaintError_;
  bool dispatchCompleted_{true};
  bool repaintRequested_{false};
  bool starting_{false};
};

std::expected<std::unique_ptr<RenderProbe>, std::error_code>
RenderProbe::Create(MessageSenderFilter filter, ReportCallback report) {
  const auto kTarget{RenderTarget::Locate()};
  if (!kTarget) {
    return std::unexpected{kTarget.error()};
  }
  const auto kWindow{rgf::win::FindVisibleUnownedWindow(GetCurrentProcessId())};
  if (!kWindow) {
    return std::unexpected{kWindow.error()};
  }
  const auto kGuiThread{rgf::win::WindowThreadId(*kWindow)};
  if (!kGuiThread) {
    return std::unexpected{kGuiThread.error()};
  }
  try {
    auto renderHook{CreateMessageHook(*kTarget, *kGuiThread, filter)};
    if (!renderHook) {
      return std::unexpected{renderHook.error()};
    }
    auto avatarHook{CreateAvatarHook(*kTarget, *kGuiThread, filter)};
    if (!avatarHook) {
      return std::unexpected{avatarHook.error()};
    }
    return std::make_unique<RenderProbe>(*kTarget, *kWindow, report,
                                         std::move(*renderHook),
                                         std::move(*avatarHook));
  } catch (const std::bad_alloc&) {
    return std::unexpected{std::make_error_code(std::errc::not_enough_memory)};
  }
}

std::atomic<RenderProbe*>& RenderProbe::DispatchTarget() noexcept {
  static std::atomic<RenderProbe*> target{nullptr};
  return target;
}

RenderProbe& RenderProbe::CurrentDispatch() noexcept {
  auto* probe{DispatchTarget().load(std::memory_order_acquire)};
  if (probe == nullptr) {
    std::terminate();
  }
  return *probe;
}

std::expected<void, std::error_code> RenderProbe::Dispatch(
    rgf::win::WindowCallback callback) {
  if (!dispatchCompleted_) {
    return std::unexpected{dispatchError_};
  }
  auto* previous{static_cast<RenderProbe*>(nullptr)};
  if (!DispatchTarget().compare_exchange_strong(previous, this,
                                                std::memory_order_acq_rel)) {
    return std::unexpected{std::error_code{ERROR_BUSY, std::system_category()}};
  }
  hookError_.clear();
  repaintError_.clear();
  repaintRequested_ = false;
  dispatchCompleted_ = false;
  const auto kDispatched{rgf::win::OnWindowThread(kWindow_, callback)};
  if (!kDispatched) {
    dispatchError_ = kDispatched.error();
    return std::unexpected{dispatchError_};
  }
  dispatchCompleted_ = true;
  DispatchTarget().store(nullptr, std::memory_order_release);
  if (hookError_) {
    return std::unexpected{hookError_};
  }
  if (repaintError_) {
    return std::unexpected{repaintError_};
  }
  return {};
}

std::expected<void, std::error_code> RenderProbe::Start() {
  starting_ = true;
  return Dispatch(&Install);
}

std::expected<void, std::error_code> RenderProbe::Stop() {
  starting_ = false;
  return Dispatch(&Remove);
}

std::error_code RenderProbe::Install() noexcept {
  auto& probe{CurrentDispatch()};
  const auto kInstalled{probe.kRenderHook_->Enable()};
  if (!kInstalled) {
    probe.hookError_ = kInstalled.error();
    return {};
  }
  const auto kAvatarsInstalled{probe.kAvatarHook_->Enable()};
  if (!kAvatarsInstalled) {
    probe.hookError_ = kAvatarsInstalled.error();
    return {};
  }
  probe.RequestRepaint();
  return {};
}

std::error_code RenderProbe::Remove() noexcept {
  auto& probe{CurrentDispatch()};
  if (probe.kRenderHook_->IsDrawing() || probe.kAvatarHook_->IsDrawing()) {
    return {ERROR_BUSY, std::system_category()};
  }
  const auto kAvatarsRemoved{probe.kAvatarHook_->Disable()};
  if (!kAvatarsRemoved) {
    probe.hookError_ = kAvatarsRemoved.error();
    return {};
  }
  const auto kRemoved{probe.kRenderHook_->Disable()};
  if (!kRemoved) {
    probe.hookError_ = kRemoved.error();
  } else if (!probe.kRenderHook_->CanRelease() ||
             !probe.kAvatarHook_->CanRelease()) {
    probe.hookError_ = {ERROR_INVALID_THREAD_ID, std::system_category()};
  }
  if (probe.kRenderHook_->IsDetached() && probe.kAvatarHook_->IsDetached()) {
    probe.RequestRepaint();
  }
  return {};
}

void RenderProbe::RequestRepaint() noexcept {
  const auto kRefreshed{kTarget_.WidgetUpdates().Update(kWindow_)};
  if (!kRefreshed) {
    repaintError_ = kRefreshed.error();
    return;
  }
  repaintRequested_ = true;
}

bool RenderProbe::CanRelease() const noexcept {
  return dispatchCompleted_ && kRenderHook_->CanRelease() &&
         kAvatarHook_->CanRelease();
}

bool RenderProbe::DispatchCompleted() const noexcept {
  return dispatchCompleted_;
}

const char* RenderProbe::FailureStep() const noexcept {
  if (!dispatchCompleted_) {
    return starting_ ? "dispatching hook installation"
                     : "dispatching hook removal";
  }
  if (hookError_) {
    return starting_ ? "installing the rendering hook"
                     : "removing the rendering hook";
  }
  return starting_ ? "requesting the initial repaint"
                   : "requesting the final repaint";
}

void RenderProbe::Report() const noexcept {
  constexpr std::size_t kReportChars{1024};
  std::array<char, kReportChars> text{};
  const auto kMetadataError{kRenderHook_->MetadataError()};
  const auto kOwnerError{kAvatarHook_->OwnerError()};
  const auto kPaintError{kAvatarHook_->PaintError()};
  const int kLength{std::snprintf(
      text.data(), text.size(),
      "render_probe=completed\nprobe_content=sender_messages_and_avatars\n"
      "gui_thread_id=%lu\n"
      "message_draw_calls=%llu\nqt_text_calls=%llu\n"
      "qt_image_calls=%llu\nmasked_text_calls=%llu\nmasked_image_calls=%llu\n"
      "message_metadata_failures=%llu\nmessage_metadata_error=%d\n"
      "message_metadata_error_category=%s\n"
      "avatar_paint_calls=%llu\nhistory_paint_calls=%llu\navatar_image_calls=%"
      "llu\nmasked_avatar_calls=%"
      "llu\n"
      "avatar_owner_failures=%llu\navatar_owner_error=%d\n"
      "avatar_owner_error_category=%s\navatar_skipped_paints=%llu\n"
      "avatar_paint_error=%d\navatar_paint_error_category=%s\nhooks_removed="
      "true\n"
      "repaint_requested=true\ndll_retained=false\n",
      kAvatarHook_->GuiThreadId(),
      static_cast<unsigned long long>(kRenderHook_->MessageCalls()),
      static_cast<unsigned long long>(kRenderHook_->TextCalls()),
      static_cast<unsigned long long>(kRenderHook_->ImageCalls()),
      static_cast<unsigned long long>(kRenderHook_->MaskedTextCalls()),
      static_cast<unsigned long long>(kRenderHook_->MaskedImageCalls()),
      static_cast<unsigned long long>(kRenderHook_->MetadataFailures()),
      kMetadataError.value(),
      kMetadataError ? kMetadataError.category().name() : "none",
      static_cast<unsigned long long>(kAvatarHook_->PaintCalls()),
      static_cast<unsigned long long>(kAvatarHook_->HistoryPaintCalls()),
      static_cast<unsigned long long>(kAvatarHook_->ImageCalls()),
      static_cast<unsigned long long>(kAvatarHook_->MaskedCalls()),
      static_cast<unsigned long long>(kAvatarHook_->OwnerFailures()),
      kOwnerError.value(), kOwnerError ? kOwnerError.category().name() : "none",
      static_cast<unsigned long long>(kAvatarHook_->SkippedPaints()),
      kPaintError.value(),
      kPaintError ? kPaintError.category().name() : "none")};
  if (kLength > 0 && static_cast<std::size_t>(kLength) < text.size()) {
    kReport_({text.data(), static_cast<std::size_t>(kLength)});
  }
}

void RenderProbe::ReportFailure(const std::error_code& error, const char* step,
                                const std::error_code& cleanupError,
                                bool retained) const {
  std::string text{
      std::string{"render_probe=failed\nstep="} + step +
      "\nreason=" + error.message() + "\nhooks_removed=" +
      (dispatchCompleted_ && kRenderHook_->IsDetached() &&
               kAvatarHook_->IsDetached()
           ? "true"
           : "false") +
      "\nrepaint_requested=" +
      (dispatchCompleted_ && repaintRequested_ ? "true" : "false") +
      "\ndll_retained=" + (retained ? "true" : "false") + "\n"};
  if (dispatchCompleted_ && repaintError_ && repaintError_ != error) {
    text += "repaint_reason=" + repaintError_.message() + "\n";
  }
  if (cleanupError) {
    text += "cleanup_reason=" + cleanupError.message() + "\n";
  }
  kReport_(text);
}

class RetainedSession {
 public:
  RetainedSession() = default;
  RetainedSession(const RetainedSession&) = delete;
  RetainedSession& operator=(const RetainedSession&) = delete;
  RetainedSession(RetainedSession&&) = delete;
  RetainedSession& operator=(RetainedSession&&) = delete;

  ~RetainedSession() { std::ignore = probe_.release(); }

  [[nodiscard]] RenderProbe* Get() const noexcept { return probe_.get(); }

  void Retain(std::unique_ptr<RenderProbe> probe) noexcept {
    if (probe_) {
      std::terminate();
    }
    probe_ = std::move(probe);
  }

 private:
  std::unique_ptr<RenderProbe> probe_;
};

[[nodiscard]] RetainedSession& RetainedProbe() noexcept {
  static RetainedSession session;
  return session;
}

void FinishFailure(std::unique_ptr<RenderProbe> probe,
                   const std::error_code& error, const char* step,
                   const std::error_code& cleanupError) {
  const bool kRetained{!probe->CanRelease()};
  const auto* const kReport{probe.get()};
  if (kRetained) {
    RetainedProbe().Retain(std::move(probe));
  }
  kReport->ReportFailure(error, step, cleanupError, kRetained);
  if (kRetained) {
    throw std::system_error{error, step};
  }
}

void RunProbe(std::unique_ptr<RenderProbe> probe, ReportCallback report) {
  try {
    const auto kStarted{probe->Start()};
    if (!kStarted) {
      const auto* kStep{probe->FailureStep()};
      std::error_code cleanupError;
      if (probe->DispatchCompleted() && !probe->CanRelease()) {
        const auto kStopped{probe->Stop()};
        if (!kStopped) {
          cleanupError = kStopped.error();
        }
      }
      FinishFailure(std::move(probe), kStarted.error(), kStep, cleanupError);
      return;
    }
    report(
        "render_probe=active\n"
        "probe_content=sender_messages_and_avatars\n"
        "duration_ms=15000\n");
    constexpr std::chrono::seconds kDuration{15};
    std::this_thread::sleep_for(kDuration);
    const auto kStopped{probe->Stop()};
    if (!kStopped) {
      const auto* kStep{probe->FailureStep()};
      FinishFailure(std::move(probe), kStopped.error(), kStep, {});
      return;
    }
    probe->Report();
  } catch (...) {
    if (probe && !probe->CanRelease()) {
      RetainedProbe().Retain(std::move(probe));
    }
    throw;
  }
}

}  // namespace

void RunRenderProbe(MessageSenderFilter filter, ReportCallback report) {
  if (report == nullptr) {
    throw std::invalid_argument{"a rendering report callback is required"};
  }
  if (RetainedProbe().Get() != nullptr) {
    throw std::system_error{std::error_code{ERROR_BUSY, std::system_category()},
                            "a rendering session is retained"};
  }
  auto probe{RenderProbe::Create(filter, report)};
  if (!probe) {
    report(std::string{"render_probe=unavailable\nreason="} +
           probe.error().message() + "\n");
    return;
  }
  RunProbe(std::move(*probe), report);
}

}  // namespace integrations::telegram
