#pragma once

#include <chrono>
#include <cstdint>
#include <integrations/doom3/internal/render_view.hpp>
#include <rgf/math/aabb.hpp>
#include <rgf/math/vec3.hpp>
#include <string>
#include <vector>

namespace integrations::doom3 {

struct EspEntity {
  rgf::math::Aabb bounds{};
  rgf::math::Vec3 origin{};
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

}  // namespace integrations::doom3
