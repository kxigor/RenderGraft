#pragma once

#include <cstddef>
#include <rgf/integrations/doom3/scene.hpp>

namespace rgf::integrations::doom3 {

[[nodiscard]] std::size_t DrawEsp(const SceneFrame& scene);

}  // namespace rgf::integrations::doom3
