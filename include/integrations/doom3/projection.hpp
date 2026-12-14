#pragma once

#include <integrations/doom3/scene_frame.hpp>
#include <optional>
#include <rgf/math/screen_types.hpp>

namespace integrations::doom3 {

[[nodiscard]] std::optional<rgf::math::ScreenRect> ProjectEntity(
    const EspEntity& entity, const internal::RenderView& view, float width,
    float height) noexcept;

}  // namespace integrations::doom3
