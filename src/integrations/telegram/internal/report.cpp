#include "report.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>

namespace integrations::telegram::internal {

namespace {

constexpr std::size_t kReportChars{1024};
using ReportBuffer = std::array<char, kReportChars>;

void SendReport(ReportCallback report, const ReportBuffer& text,
                int length) noexcept {
  if (length > 0 && static_cast<std::size_t>(length) < text.size()) {
    report({text.data(), static_cast<std::size_t>(length)});
  }
}

[[nodiscard]] const char* Category(const std::error_code& error) noexcept {
  return error ? error.category().name() : "none";
}

}  // namespace

void ReportActive(ReportCallback report,
                  std::chrono::milliseconds duration) noexcept {
  ReportBuffer text{};
  const int kLength{std::snprintf(text.data(), text.size(),
                                  "render_probe=active\n"
                                  "probe_content=sender_messages_and_avatars\n"
                                  "duration_ms=%lld\n",
                                  static_cast<long long>(duration.count()))};
  SendReport(report, text, kLength);
}

void ReportCompleted(ReportCallback report, const ProbeStats& stats) noexcept {
  ReportBuffer text{};
  const int kLength{
      std::snprintf(text.data(), text.size(),
                    "render_probe=completed\n"
                    "probe_content=sender_messages_and_avatars\n"
                    "gui_thread_id=%lu\n"
                    "message_draw_calls=%llu\n"
                    "qt_text_calls=%llu\n"
                    "qt_image_calls=%llu\n"
                    "masked_text_calls=%llu\n"
                    "masked_image_calls=%llu\n"
                    "message_metadata_failures=%llu\n"
                    "message_metadata_error=%d\n"
                    "message_metadata_error_category=%s\n"
                    "avatar_paint_calls=%llu\n"
                    "history_paint_calls=%llu\n"
                    "avatar_image_calls=%llu\n"
                    "masked_avatar_calls=%llu\n"
                    "avatar_owner_failures=%llu\n"
                    "avatar_owner_error=%d\n"
                    "avatar_owner_error_category=%s\n"
                    "avatar_skipped_paints=%llu\n"
                    "avatar_paint_error=%d\n"
                    "avatar_paint_error_category=%s\n"
                    "hooks_removed=true\n"
                    "repaint_requested=true\n"
                    "dll_retained=false\n",
                    static_cast<unsigned long>(stats.guiThreadId),
                    static_cast<unsigned long long>(stats.messageCalls),
                    static_cast<unsigned long long>(stats.textCalls),
                    static_cast<unsigned long long>(stats.imageCalls),
                    static_cast<unsigned long long>(stats.maskedTextCalls),
                    static_cast<unsigned long long>(stats.maskedImageCalls),
                    static_cast<unsigned long long>(stats.metadataFailures),
                    stats.metadataError.value(), Category(stats.metadataError),
                    static_cast<unsigned long long>(stats.avatarPaintCalls),
                    static_cast<unsigned long long>(stats.historyPaintCalls),
                    static_cast<unsigned long long>(stats.avatarImageCalls),
                    static_cast<unsigned long long>(stats.maskedAvatarCalls),
                    static_cast<unsigned long long>(stats.ownerFailures),
                    stats.ownerError.value(), Category(stats.ownerError),
                    static_cast<unsigned long long>(stats.skippedPaints),
                    stats.paintError.value(), Category(stats.paintError))};
  SendReport(report, text, kLength);
}

void ReportFailure(ReportCallback report, const ProbeFailure& failure) {
  std::string text{
      std::string{"render_probe=failed\nstep="} + failure.step +
      "\nreason=" + failure.error.message() +
      "\nhooks_removed=" + (failure.hooksRemoved ? "true" : "false") +
      "\nrepaint_requested=" + (failure.repaintRequested ? "true" : "false") +
      "\ndll_retained=" + (failure.retained ? "true" : "false") + "\n"};
  if (failure.repaintError && failure.repaintError != failure.error) {
    text += "repaint_reason=" + failure.repaintError.message() + "\n";
  }
  if (failure.cleanupError) {
    text += "cleanup_reason=" + failure.cleanupError.message() + "\n";
  }
  report(text);
}

void ReportUnavailable(ReportCallback report, const std::error_code& error) {
  report(std::string{"render_probe=unavailable\nreason="} + error.message() +
         "\n");
}

}  // namespace integrations::telegram::internal
