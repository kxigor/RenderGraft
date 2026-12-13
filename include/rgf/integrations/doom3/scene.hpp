#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <rgf/integrations/doom3/internal/layout.hpp>
#include <rgf/integrations/doom3/module.hpp>
#include <rgf/math/aabb.hpp>
#include <string>
#include <system_error>
#include <vector>

namespace rgf::integrations::doom3 {

struct EspEntity {
  math::Aabb bounds{};
  math::Vec3 origin{};
  internal::Basis axis{};
  std::string name;
  std::int32_t health{};
  bool visible{};
};

struct SceneFrame {
  internal::RenderView view{};
  std::vector<EspEntity> entities;
  std::chrono::steady_clock::time_point captured;
};

[[nodiscard]] std::expected<SceneFrame, std::error_code> CaptureScene(
    const Module& module, std::int32_t client);

}  // namespace rgf::integrations::doom3
