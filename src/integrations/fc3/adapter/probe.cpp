#include "probe.hpp"

#include <cstdint>
#include <expected>
#include <integrations/fc3/camera.hpp>
#include <integrations/fc3/diagnostics.hpp>
#include <integrations/fc3/settings.hpp>
#include <integrations/fc3/trace.hpp>
#include <optional>
#include <rgf/app/log.hpp>
#include <system_error>

namespace integrations::fc3::adapter {

namespace {

constexpr std::uint64_t kTraceInterval{60};
constexpr float kTraceReach{100.0F};
constexpr std::uint64_t kTraceWait{20};

void LogAnswer(int query, const integrations::fc3::TraceAnswer& answer) {
  if (answer.hits == 0) {
    rgf::app::Logf("[rgf] trace %d: clear, nothing in the way\n", query);
    return;
  }

  rgf::app::Logf("[rgf] trace %d: %u hit(s), first %.2f %.2f %.2f\n", query,
                 answer.hits, static_cast<double>(answer.first.point.x),
                 static_cast<double>(answer.first.point.y),
                 static_cast<double>(answer.first.point.z));
}

}  // namespace

void ProbeTrace() {
  static std::uint64_t frames{0};
  static std::optional<int> pending;
  static std::uint64_t waited{0};

  ++frames;
  if (!rgf::config::Current().traceProbe.load()) {
    pending.reset();
    return;
  }

  if (pending) {
    const std::optional<integrations::fc3::TraceAnswer> kAnswer{
        integrations::fc3::TraceLook(*pending)};
    ++waited;
    if (kAnswer) {
      LogAnswer(*pending, *kAnswer);
      pending.reset();
      return;
    }
    if (waited < kTraceWait) {
      return;
    }

    rgf::app::Logf("[rgf] trace %d: never filed after %llu frames\n", *pending,
                   kTraceWait);
    pending.reset();
    return;
  }
  if (frames % kTraceInterval != 0) {
    return;
  }

  const std::expected<integrations::fc3::CameraBasis, std::error_code> kCamera{
      integrations::fc3::ReadCamera()};
  if (!kCamera) {
    return;
  }

  pending = integrations::fc3::TraceSegment(
      kCamera->position, kCamera->position + (kCamera->forward * kTraceReach));
  waited = 0;
  if (!pending) {
    rgf::app::Log("[rgf] trace: no collision world\n");
  }
}

void LogStatus(std::uint64_t frames) {
  const integrations::fc3::Diagnostics kReport{
      integrations::fc3::Diagnostics::Read()};
  const std::expected<integrations::fc3::CameraBasis, std::error_code> kCamera{
      integrations::fc3::ReadCamera()};

  if (!kCamera) {
    rgf::app::Logf("[rgf] frame %llu | view %llX | %s\n", frames,
                   static_cast<std::uint64_t>(kReport.cameraView),
                   kCamera.error().message().c_str());
    return;
  }

  rgf::app::Logf(
      "[rgf] frame %llu | view %llX | pos %.1f %.1f %.1f | fov %.4f | "
      "render %dx%d\n",
      frames, static_cast<std::uint64_t>(kReport.cameraView),
      static_cast<double>(kCamera->position.x),
      static_cast<double>(kCamera->position.y),
      static_cast<double>(kCamera->position.z),
      static_cast<double>(kCamera->fovRadians), kReport.viewportWidth,
      kReport.viewportHeight);
}

}  // namespace integrations::fc3::adapter
