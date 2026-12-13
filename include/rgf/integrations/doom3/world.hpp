#pragma once

#include <cstdint>
#include <expected>
#include <rgf/integrations/doom3/aim.hpp>
#include <rgf/integrations/doom3/internal/layout.hpp>
#include <rgf/integrations/doom3/module.hpp>
#include <system_error>

namespace rgf::integrations::doom3 {

struct FrameStats {
  std::uint32_t player{};
  std::uint32_t candidates{};
  std::uint32_t visible{};
  std::uint32_t target{};
  bool held{};
  bool corrected{};
};

class World {
 public:
  World(const Module& module, HWND window, const Settings& settings) noexcept;

  [[nodiscard]] std::expected<FrameStats, std::error_code> Update(
      internal::Actor* player) noexcept;

 private:
  [[nodiscard]] std::expected<FrameStats, std::error_code> AimAt(
      internal::Actor* player, std::int32_t time, std::uint32_t tracked,
      FrameStats stats) noexcept;

  [[nodiscard]] std::expected<void, std::error_code> Collect(
      internal::Actor* player, const math::Vec3& origin,
      const internal::Basis& gravity, Aim& aim,
      FrameStats& stats) const noexcept;

  const Module& kModule_;
  const HWND__* const kWindow_;
  const Settings& kSettings_;
  std::uint32_t tracked_{};
  std::int32_t previousTime_{};
};

}  // namespace rgf::integrations::doom3
