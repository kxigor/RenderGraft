#include <cmath>
#include <cstdint>
#include <expected>
#include <integrations/fc3/camera.hpp>
#include <integrations/fc3/diagnostics.hpp>
#include <integrations/fc3/error.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/math/direction.hpp>
#include <rgf/process/memory.hpp>
#include <system_error>

#include "internal/components.hpp"
#include "internal/layout.hpp"
#include "internal/limits.hpp"
#include "internal/read.hpp"

namespace integrations::fc3 {

rgf::math::ViewAngles ViewAnglesTo(const rgf::math::Vec3& direction) noexcept {
  const rgf::math::ViewAngles kWorld{rgf::math::AnglesOf(direction)};

  return rgf::math::ViewAngles{
      .yaw = rgf::math::WrapAngle(kWorld.yaw - rgf::math::kQuarterTurn),
      .pitch = kWorld.pitch};
}

std::optional<rgf::math::ViewAngles> ReadViewAngles(
    std::uintptr_t state) noexcept {
  const Engine kAngles{state + kCameraAnglesA};
  const std::optional<float> kPitch{kAngles.Field<float>(kViewAnglePitch)};
  const std::optional<float> kYaw{kAngles.Field<float>(kViewAngleYaw)};
  if (!kPitch || !kYaw || !std::isfinite(*kPitch) || !std::isfinite(*kYaw)) {
    return std::nullopt;
  }

  return rgf::math::ViewAngles{.yaw = *kYaw, .pitch = *kPitch};
}

bool ReproducesTheView(std::uintptr_t state,
                       const rgf::math::Vec3& forward) noexcept {
  const std::optional<rgf::math::ViewAngles> kStanding{ReadViewAngles(state)};
  if (!kStanding) {
    return false;
  }

  const rgf::math::ViewAngles kWanted{ViewAnglesTo(forward)};

  return std::fabs(rgf::math::WrapAngle(kStanding->pitch - kWanted.pitch)) <
             kViewAngleAgreement &&
         std::fabs(rgf::math::WrapAngle(kStanding->yaw - kWanted.yaw)) <
             kViewAngleAgreement;
}

std::optional<std::uintptr_t> FindViewAngles(
    std::uintptr_t playerEntity, const rgf::math::Vec3& forward) noexcept {
  return FirstComponent(
      playerEntity,
      [&forward](std::uintptr_t part) -> std::optional<std::uintptr_t> {
        const std::optional<std::uintptr_t> kState{
            Engine{part}.Pointer(kCameraState)};
        if (!kState || !ReproducesTheView(*kState, forward)) {
          return std::nullopt;
        }

        return kState;
      });
}

bool WriteViewAngles(std::uintptr_t state,
                     const rgf::math::ViewAngles& angles) noexcept {
  if (!std::isfinite(angles.pitch) || !std::isfinite(angles.yaw)) {
    return false;
  }

  bool written{false};
  for (const std::uintptr_t kBlock :
       {kCameraAnglesA, kCameraAnglesCommit, kCameraAnglesSource}) {
    const std::uintptr_t kAngles{state + kBlock};
    if (rgf::process::WriteAt<float>(kAngles + kViewAnglePitch, angles.pitch) &&
        rgf::process::WriteAt<float>(kAngles + kViewAngleYaw, angles.yaw)) {
      written = true;
    }
  }

  return written;
}

std::expected<CameraBasis, std::error_code> ReadCamera() noexcept {
  const Diagnostics kReport{Diagnostics::Read()};
  if (kReport.cameraView == 0) {
    return std::unexpected{make_error_code(Error::CameraUnavailable)};
  }

  const Engine kView{kReport.cameraView};
  const std::optional<rgf::math::Vec3> kPosition{
      kView.Field<rgf::math::Vec3>(kViewPosition)};
  const std::optional<rgf::math::Vec3> kForward{
      kView.Field<rgf::math::Vec3>(kViewForward)};
  const std::optional<rgf::math::Vec3> kUp{
      kView.Field<rgf::math::Vec3>(kViewUp)};
  const std::optional<float> kFov{kView.Field<float>(kViewVerticalFov)};
  const std::optional<float> kFovHorizontal{
      kView.Field<float>(kViewHorizontalFov)};
  if (!kPosition || !kForward || !kUp || !kFov || !kFovHorizontal) {
    return std::unexpected{make_error_code(Error::CameraNotFound)};
  }

  if (!kForward->IsUnitLength(kUnitTolerance) ||
      !kUp->IsUnitLength(kUnitTolerance) || *kFov < kMinFov ||
      *kFov > kMaxFov || *kFovHorizontal < kMinFov ||
      *kFovHorizontal > kMaxFov) {
    return std::unexpected{make_error_code(Error::CameraNotSane)};
  }

  const std::optional<rgf::math::Vec3> kRight{
      kView.Field<rgf::math::Vec3>(kViewRight)};

  return CameraBasis{.position = *kPosition,
                     .forward = *kForward,
                     .upAxis = *kUp,
                     .right = (kRight && kRight->IsUnitLength(kUnitTolerance))
                                  ? *kRight
                                  : kForward->Cross(*kUp),
                     .fovRadians = *kFov,
                     .fovHorizontalRadians = *kFovHorizontal};
}

}  // namespace integrations::fc3
