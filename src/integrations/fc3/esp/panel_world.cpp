#include <imgui.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <integrations/fc3/camera_basis.hpp>
#include <integrations/fc3/diagnostics.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/render/frame.hpp>

#include "panel.hpp"

namespace integrations::fc3::esp {

namespace {

constexpr std::array kRejectionNames{"no vtable",        "not rigid",
                                     "bad box",          "not finite",
                                     "beyond the world", "template spawn"};

static_assert(kRejectionNames.size() == kRejectionCount);

void ShowAngle(const char* label, float radians) {
  ImGui::Text("%-18s %.4f rad = %.2f deg", label, static_cast<double>(radians),
              static_cast<double>(rgf::math::Degrees(radians)));
}

void ShowCensus() {
  const EntitySnapshot& kSnapshot{LastSnapshot()};
  ImGui::Text("%-18s %u", "in the world", kSnapshot.count);
  ImGui::Text("%-18s %u", "over capacity", kSnapshot.dropped);
  ImGui::Text("%-18s %u", "humanoid boxes", kSnapshot.humanoids);
  ImGui::Text("%-18s %u", "pawns", kSnapshot.pawns);
  ImGui::Text("%-18s %u", "via component", kSnapshot.viaComponent);
  ImGui::Text("%-18s %u hit  %u query", "region cache", kSnapshot.regionHits,
              kSnapshot.regionQueries);

  ImGui::SeparatorText("dropped, by reason");
  ImGui::Text("%-18s %u", "unreadable", kSnapshot.unreadable);
  ImGui::Text("%-18s %u", "not an entity", kSnapshot.foreignClass);
  for (std::size_t reason{0}; reason < kRejectionCount; ++reason) {
    ImGui::Text("%-18s %u", kRejectionNames.at(reason),
                kSnapshot.rejected.at(reason));
  }

  ImGui::SeparatorText("by update-group type");
  for (std::size_t type{0}; type < kGroupTypes; ++type) {
    const std::uint32_t kTaken{kSnapshot.acceptedByType.at(type)};
    const std::uint32_t kLost{kSnapshot.droppedByType.at(type)};
    if (kTaken == 0 && kLost == 0) {
      continue;
    }
    ImGui::Text("type %-12zu %5u kept   %5u dropped", type, kTaken, kLost);
  }
}

void ShowAddress(const char* label, std::uintptr_t value) {
  if (value == 0) {
    ImGui::Text("%-18s --", label);
    return;
  }
  ImGui::Text("%-18s %llX", label, static_cast<std::uint64_t>(value));
}

void ShowAxis(const char* label, const rgf::math::Vec3& axis) {
  ImGui::Text("%-18s %8.3f %8.3f %8.3f  |%.3f|", label,
              static_cast<double>(axis.x), static_cast<double>(axis.y),
              static_cast<double>(axis.z), static_cast<double>(axis.Length()));
}

void ShowPoint(const char* label,
               const std::optional<rgf::math::ScreenPoint>& point) {
  if (!point) {
    ImGui::Text("%-18s behind the camera", label);
    return;
  }
  ImGui::Text("%-18s %8.1f %8.1f", label, static_cast<double>(point->x),
              static_cast<double>(point->y));
}

}  // namespace

void ShowChain(const Diagnostics& report, const ImVec2& display,
               rgf::render::SurfaceSizeCallback& backBufferSize) {
  ImGui::SeparatorText("chain");
  ShowAddress("module base", report.moduleBase);
  ShowAddress("container addr", report.containerAddress);
  ShowAddress("container", report.container);
  ImGui::Text("%-18s %d", "live flag", report.liveFlag);
  ShowAddress("manager", report.manager);
  ShowAddress("camera view", report.cameraView);

  ImGui::SeparatorText("viewport");
  ShowAddress("block addr", report.viewportAddress);
  ShowAddress("block", report.viewportBlock);
  ImGui::Text("%-18s %d x %d  (not used)", "game render", report.viewportWidth,
              report.viewportHeight);
  const rgf::render::SurfaceSize kBackBuffer{backBufferSize()};
  ImGui::Text("%-18s %u x %u", "back buffer", kBackBuffer.width,
              kBackBuffer.height);
  ImGui::Text("%-18s %.0f x %.0f  (used)", "imgui display",
              static_cast<double>(display.x), static_cast<double>(display.y));

  const EntityCensus kCensus{LastCensus()};
  ImGui::SeparatorText("entities");
  ImGui::Text("%-18s %u", "update frames", kCensus.frames);
  ImGui::Text("%-18s %u", "passes / frame", kCensus.calls);
  ImGui::Text("%-18s %u", "groups", kCensus.groups);
  ImGui::Text("%-18s %u", "entities", kCensus.entities);
  ImGui::Text("%-18s %u", "groups skipped", kCensus.skipped);

  ShowCensus();
}

void ShowCamera(const CameraBasis& camera, const rgf::math::Vec3& right,
                float aspect, float verticalFov) {
  ShowAxis("position", camera.position);
  ShowAxis("forward", camera.forward);
  ShowAxis("up", camera.upAxis);
  ShowAxis("right", right);
  ShowAngle("fov h (engine)", camera.fovHorizontalRadians);
  ShowAngle("fov v (derived)", verticalFov);
  ShowAngle("fov v (field)", camera.fovRadians);
  ImGui::Text("%-18s %.4f", "aspect", static_cast<double>(aspect));
}

void ShowMarkers(const ImVec2& display,
                 const std::optional<rgf::math::ScreenPoint>& ahead,
                 const std::optional<rgf::math::ScreenPoint>& probe) {
  ImGui::SeparatorText("markers");
  ImGui::Text("%-18s %8.1f %8.1f", "screen centre",
              static_cast<double>(display.x * rgf::math::kHalf),
              static_cast<double>(display.y * rgf::math::kHalf));
  ShowPoint("ahead 2m", ahead);
  ShowPoint("right 2m at 10m", probe);
}

}  // namespace integrations::fc3::esp
