#pragma once

#include <imgui.h>

#include <optional>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/screen_types.hpp>
#include <rgf/math/vec3.hpp>

namespace rgf::esp {

void DrawEntities(const math::Vec3& eye, const math::Matrix4& projection,
                  const ImVec2& display);

void DrawCrosshair(const std::optional<math::ScreenPoint>& point, ImU32 colour);

void DrawAimCone(const ImVec2& display, float verticalFov);

}  // namespace rgf::esp
