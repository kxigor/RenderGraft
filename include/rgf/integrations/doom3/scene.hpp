#pragma once

#include <cstdint>
#include <expected>
#include <rgf/integrations/doom3/scene_frame.hpp>
#include <system_error>

namespace rgf::integrations::doom3 {

class Module;

[[nodiscard]] std::expected<SceneFrame, std::error_code> CaptureScene(
    const Module& module, std::int32_t client);

}  // namespace rgf::integrations::doom3
