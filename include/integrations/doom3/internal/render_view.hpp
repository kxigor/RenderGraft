#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <rgf/math/vec3.hpp>

namespace integrations::doom3::internal {

inline constexpr std::size_t kAxisCount{3};

struct Basis {
  [[nodiscard]] rgf::math::Vec3 Project(
      const rgf::math::Vec3& vector) const noexcept {
    return rgf::math::Vec3{.x = axes.at(0).Dot(vector),
                           .y = axes.at(1).Dot(vector),
                           .z = axes.at(2).Dot(vector)};
  }

  std::array<rgf::math::Vec3, kAxisCount> axes{};
};

struct RenderView {
  std::int32_t identity{};
  std::int32_t x{};
  std::int32_t y{};
  std::int32_t width{};
  std::int32_t height{};
  float horizontalFov{};
  float verticalFov{};
  rgf::math::Vec3 origin{};
  Basis axis{};
};

inline constexpr std::size_t kRenderViewOriginOffset{0x1c};
inline constexpr std::size_t kRenderViewAxisOffset{0x28};
inline constexpr std::size_t kRenderViewPrefixSize{0x4c};

static_assert(sizeof(Basis) == kAxisCount * sizeof(rgf::math::Vec3));
static_assert(offsetof(RenderView, origin) == kRenderViewOriginOffset);
static_assert(offsetof(RenderView, axis) == kRenderViewAxisOffset);
static_assert(sizeof(RenderView) == kRenderViewPrefixSize);

}  // namespace integrations::doom3::internal
