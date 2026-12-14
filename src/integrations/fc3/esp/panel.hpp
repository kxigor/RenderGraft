#pragma once

#include <imgui.h>

#include <optional>
#include <rgf/math/screen_types.hpp>
#include <rgf/math/vec3.hpp>
#include <rgf/render/frame.hpp>

namespace integrations::fc3 {

struct CameraBasis;
struct Diagnostics;

}  // namespace integrations::fc3

namespace integrations::fc3::esp {

void ShowChain(const Diagnostics& report, const ImVec2& display,
               rgf::render::SurfaceSizeCallback& backBufferSize);

void ShowCamera(const CameraBasis& camera, const rgf::math::Vec3& right,
                float aspect, float verticalFov);

void ShowMarkers(const ImVec2& display,
                 const std::optional<rgf::math::ScreenPoint>& ahead,
                 const std::optional<rgf::math::ScreenPoint>& probe);

void ShowEntities(const rgf::math::Vec3& eye, const rgf::math::Vec3& forward);

void ShowVtables();

void ShowPools(const rgf::math::Vec3& eye);

}  // namespace integrations::fc3::esp
