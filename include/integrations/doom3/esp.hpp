#pragma once

#include <cstddef>
#include <integrations/doom3/scene_frame.hpp>

namespace rgf::integrations::doom3 {

[[nodiscard]] std::size_t DrawEsp(const SceneFrame& scene);

}  // namespace rgf::integrations::doom3
