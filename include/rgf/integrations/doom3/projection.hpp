#pragma once

#include <optional>
#include <rgf/integrations/doom3/scene.hpp>
#include <rgf/math/screen.hpp>

namespace rgf::integrations::doom3 {

[[nodiscard]] std::optional<math::ScreenRect> ProjectEntity(
    const EspEntity& entity, const internal::RenderView& view, float width,
    float height) noexcept;

}  // namespace rgf::integrations::doom3
