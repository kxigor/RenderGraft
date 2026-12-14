#pragma once

#include <cstddef>
#include <rgf/integrations/talos/scene_frame.hpp>

namespace rgf::integrations::talos {

[[nodiscard]] std::size_t DrawEsp(const SceneFrame& scene) noexcept;

}  // namespace rgf::integrations::talos
