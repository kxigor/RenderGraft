#pragma once

#include <integrations/talos/scene.hpp>

namespace integrations::talos::linux_profile {

[[nodiscard]] const SceneProfile& GetSceneProfile() noexcept;

}  // namespace integrations::talos::linux_profile
