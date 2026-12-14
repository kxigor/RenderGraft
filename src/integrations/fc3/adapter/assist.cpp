#include "assist.hpp"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <expected>
#include <integrations/fc3/aimbot/aimbot.hpp>
#include <integrations/fc3/camera.hpp>
#include <integrations/fc3/settings.hpp>
#include <integrations/fc3/snapshot.hpp>
#include <optional>
#include <rgf/math/angle.hpp>
#include <rgf/math/vec3.hpp>
#include <system_error>

#include "target.hpp"

namespace integrations::fc3::adapter {

namespace {

constexpr int kAimKey{VK_XBUTTON1};

constexpr std::uint64_t kFireCycle{5};
constexpr std::uint64_t kFireDown{4};

[[nodiscard]] bool IsHeld(int key) noexcept {
  constexpr unsigned kDownBit{0x8000U};

  return (static_cast<unsigned>(GetAsyncKeyState(key)) & kDownBit) != 0U;
}

[[nodiscard]] bool OwnWindowHasFocus() noexcept {
  DWORD owner{0};
  if (GetWindowThreadProcessId(GetForegroundWindow(), &owner) == 0) {
    return false;
  }

  return owner == GetCurrentProcessId();
}

void HoldFire(bool wanted) noexcept {
  static bool held{false};
  static std::uint64_t phase{0};

  const bool kDown{wanted && (phase % kFireCycle) < kFireDown};
  phase = wanted ? phase + 1 : 0;
  if (kDown == held) {
    return;
  }

  INPUT input{};
  input.type = INPUT_MOUSE;
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access)
  input.mi.dwFlags = kDown ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
  if (SendInput(1, &input, sizeof(input)) == 1) {
    held = kDown;
  }
}

[[nodiscard]] std::optional<float> AimAt(
    std::uintptr_t state, const rgf::math::Vec3& point,
    const integrations::fc3::CameraBasis& camera) noexcept {
  const std::optional<rgf::math::ViewAngles> kCurrent{
      integrations::fc3::ReadViewAngles(state)};
  if (!kCurrent) {
    return std::nullopt;
  }

  const rgf::math::ViewAngles kWanted{
      integrations::fc3::ViewAnglesTo(point - camera.position)};
  const rgf::math::ViewAngles kLeft{rgf::math::Difference(*kCurrent, kWanted)};
  const rgf::math::ViewAngles kStep{
      rgf::math::Share(kLeft, rgf::config::Current().aimSmoothing.load())};

  integrations::fc3::WriteViewAngles(
      state, rgf::math::ViewAngles{
                 .yaw = rgf::math::WrapAngle(kCurrent->yaw + kStep.yaw),
                 .pitch = kCurrent->pitch + kStep.pitch});

  return std::hypot(kLeft.yaw - kStep.yaw, kLeft.pitch - kStep.pitch);
}

}  // namespace

void RunAssist() noexcept {
  const rgf::config::Settings& kSettings{rgf::config::Current()};
  if (!kSettings.aimEnabled.load() || !IsHeld(kAimKey)) {
    HoldFire(false);
    return;
  }

  const std::expected<integrations::fc3::CameraBasis, std::error_code> kCamera{
      integrations::fc3::ReadCamera()};
  if (!kCamera) {
    HoldFire(false);
    return;
  }

  const integrations::fc3::EntitySnapshot& kSnapshot{
      integrations::fc3::LastSnapshot()};
  const std::uintptr_t kState{CameraState(kSnapshot, kCamera->forward)};
  const std::optional<rgf::aimbot::Target> kTarget{Pick(kSnapshot, *kCamera)};
  if (kState == 0 || !kTarget) {
    HoldFire(false);
    return;
  }

  const std::optional<float> kRest{AimAt(kState, kTarget->point, *kCamera)};

  HoldFire(kSettings.autoFire.load() && OwnWindowHasFocus() && kRest &&
           *kRest <= rgf::math::HalfAngle(kSettings.autoFireCone.load()));
}

}  // namespace integrations::fc3::adapter
