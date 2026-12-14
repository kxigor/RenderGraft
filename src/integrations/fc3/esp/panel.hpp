#pragma once

#include <imgui.h>

#include <optional>
#include <rgf/math/screen_types.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::integrations::fc3 {

struct CameraBasis;
struct Diagnostics;

}  // namespace rgf::integrations::fc3

namespace rgf::esp {

void ShowChain(const integrations::fc3::Diagnostics& report,
               const ImVec2& display);

void ShowCamera(const integrations::fc3::CameraBasis& camera,
                const math::Vec3& right, float aspect, float verticalFov);

void ShowMarkers(const ImVec2& display,
                 const std::optional<math::ScreenPoint>& ahead,
                 const std::optional<math::ScreenPoint>& probe);

void ShowEntities(const math::Vec3& eye, const math::Vec3& forward);

void ShowVtables();

void ShowPools(const math::Vec3& eye);

}  // namespace rgf::esp
