#pragma once

#include <chrono>
#include <cstdint>
#include <integrations/telegram/render_probe.hpp>
#include <system_error>

namespace integrations::telegram::internal {

struct ProbeStats {
  std::error_code metadataError{};
  std::error_code ownerError{};
  std::error_code paintError{};
  std::uint32_t guiThreadId{};
  std::uint64_t messageCalls{};
  std::uint64_t textCalls{};
  std::uint64_t imageCalls{};
  std::uint64_t maskedTextCalls{};
  std::uint64_t maskedImageCalls{};
  std::uint64_t metadataFailures{};
  std::uint64_t avatarPaintCalls{};
  std::uint64_t historyPaintCalls{};
  std::uint64_t avatarImageCalls{};
  std::uint64_t maskedAvatarCalls{};
  std::uint64_t ownerFailures{};
  std::uint64_t skippedPaints{};
};

struct ProbeFailure {
  const char* step;
  std::error_code error;
  bool hooksRemoved;
  bool repaintRequested;
  bool retained;
  std::error_code repaintError;
  std::error_code cleanupError;
};

void ReportActive(ReportCallback report,
                  std::chrono::milliseconds duration) noexcept;
void ReportCompleted(ReportCallback report, const ProbeStats& stats) noexcept;
void ReportFailure(ReportCallback report, const ProbeFailure& failure);
void ReportUnavailable(ReportCallback report, const std::error_code& error);

}  // namespace integrations::telegram::internal
