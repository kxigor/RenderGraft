#pragma once

#include <integrations/doom3/scene_frame.hpp>
#include <optional>
#include <rgf/math/screen_types.hpp>

namespace rgf::integrations::doom3 {

[[nodiscard]] std::optional<math::ScreenRect> ProjectEntity(
    const EspEntity& entity, const internal::RenderView& view, float width,
    float height) noexcept;

}  // namespace rgf::integrations::doom3
