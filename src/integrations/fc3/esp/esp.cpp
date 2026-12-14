#include <imgui.h>

#include <expected>
#include <integrations/fc3/camera.hpp>
#include <integrations/fc3/diagnostics.hpp>
#include <integrations/fc3/esp/esp.hpp>
#include <integrations/fc3/settings.hpp>
#include <optional>
#include <rgf/math/projection.hpp>
#include <rgf/math/screen.hpp>
#include <system_error>

#include "draw.hpp"
#include "panel.hpp"

namespace integrations::fc3::esp {

namespace {

constexpr float kNearPlane{0.1F};
constexpr float kFarPlane{10000.0F};
constexpr float kAheadDistance{2.0F};
constexpr float kProbeDistance{10.0F};
constexpr float kProbeOffset{2.0F};
constexpr float kPanelWidth{540.0F};
constexpr float kPanelHeight{1180.0F};

constexpr ImU32 kAheadColour{0xFF00FF00};
constexpr ImU32 kRightColour{0xFF0080FF};

struct Markers {
  std::optional<rgf::math::ScreenPoint> ahead;
  std::optional<rgf::math::ScreenPoint> probe;
};

[[nodiscard]] Markers ProjectMarkers(const rgf::math::Matrix4& projection,
                                     const rgf::math::Vec3& eye,
                                     const rgf::math::Vec3& forward,
                                     const rgf::math::Vec3& right,
                                     const ImVec2& display) noexcept {
  return Markers{
      .ahead = rgf::math::WorldToScreen(
          projection, eye + (forward * kAheadDistance), display.x, display.y),
      .probe = rgf::math::WorldToScreen(
          projection, eye + (forward * kProbeDistance) + (right * kProbeOffset),
          display.x, display.y)};
}

void ShowPanelBody(const rgf::math::Vec3& eye, const rgf::math::Vec3& forward,
                   const ImVec2& display, const Markers& markers) {
  ShowMarkers(display, markers.ahead, markers.probe);
  ShowPools(eye);
  ShowEntities(eye, forward);
  ShowVtables();
}

void ShowPanel(const CameraBasis& camera, const ImVec2& display,
               const Markers& markers,
               rgf::render::SurfaceSizeCallback& backBufferSize) {
  const float kAspect{display.x / display.y};

  ImGui::SetNextWindowSize(ImVec2{kPanelWidth, kPanelHeight},
                           ImGuiCond_FirstUseEver);
  ImGui::Begin("ESP");
  ShowChain(Diagnostics::Read(), display, backBufferSize);
  ImGui::SeparatorText("camera");
  ShowCamera(camera, camera.right, kAspect,
             rgf::math::VerticalFov(camera.fovHorizontalRadians, kAspect));
  ShowPanelBody(camera.position, camera.forward, display, markers);
  ImGui::End();
}

void ShowNoCamera(const char* reason) {
  ImGui::Begin("ESP");
  ImGui::TextUnformatted(reason);
  ImGui::End();
}

}  // namespace

void DrawFrame(rgf::render::SurfaceSizeCallback& backBufferSize) noexcept {
  if (!settings::Current().espEnabled.load()) {
    return;
  }

  const bool kPanel{settings::Current().espPanel.load()};
  const ImVec2 kDisplay{ImGui::GetIO().DisplaySize};
  const std::expected<CameraBasis, std::error_code> kCamera{ReadCamera()};
  if (!kCamera) {
    if (kPanel) {
      ShowNoCamera(kCamera.error().message().c_str());
    }
    return;
  }
  if (kDisplay.x <= 0.0F || kDisplay.y <= 0.0F) {
    if (kPanel) {
      ShowNoCamera("the imgui display size is empty");
    }
    return;
  }

  const float kAspect{kDisplay.x / kDisplay.y};
  const float kVerticalFov{
      rgf::math::VerticalFov(kCamera->fovHorizontalRadians, kAspect)};
  const rgf::math::Matrix4 kViewProjection{
      Multiply(rgf::math::BuildView(kCamera->position, kCamera->forward,
                                    kCamera->upAxis, kCamera->right),
               rgf::math::BuildProjection(kVerticalFov, kAspect, kNearPlane,
                                          kFarPlane))};
  const Markers kMarkers{ProjectMarkers(kViewProjection, kCamera->position,
                                        kCamera->forward, kCamera->right,
                                        kDisplay)};

  if (kPanel) {
    ShowPanel(*kCamera, kDisplay, kMarkers, backBufferSize);
  }

  DrawEntities(kCamera->position, kViewProjection, kDisplay);
  DrawAimCone(kDisplay, kVerticalFov);
  DrawCrosshair(kMarkers.ahead, kAheadColour);
}

}  // namespace integrations::fc3::esp
