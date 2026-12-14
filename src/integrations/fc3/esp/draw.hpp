#pragma once

#include <imgui.h>

#include <optional>
#include <rgf/math/matrix4.hpp>
#include <rgf/math/screen_types.hpp>
#include <rgf/math/vec3.hpp>

namespace integrations::fc3::esp {

void DrawEntities(const rgf::math::Vec3& eye,
                  const rgf::math::Matrix4& projection, const ImVec2& display);

void DrawCrosshair(const std::optional<rgf::math::ScreenPoint>& point,
                   ImU32 colour);

void DrawAimCone(const ImVec2& display, float verticalFov);

}  // namespace integrations::fc3::esp
