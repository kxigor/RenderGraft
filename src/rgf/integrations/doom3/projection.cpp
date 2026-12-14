#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <rgf/integrations/doom3/projection.hpp>
#include <rgf/math/angle.hpp>

namespace rgf::integrations::doom3 {
namespace {

constexpr float kNearPlane{0.1F};
constexpr float kMaximumBoundsSpan{65536.0F};
constexpr float kVirtualWidth{640.0F};
constexpr float kVirtualHeight{480.0F};
constexpr std::array<std::array<std::size_t, 2>, 12> kEdges{{{0, 1},
                                                             {0, 2},
                                                             {0, 4},
                                                             {1, 3},
                                                             {1, 5},
                                                             {2, 3},
                                                             {2, 6},
                                                             {3, 7},
                                                             {4, 5},
                                                             {4, 6},
                                                             {5, 7},
                                                             {6, 7}}};

struct Projection {
  float left{};
  float top{};
  float width{};
  float height{};
  float horizontalScale{};
  float verticalScale{};
};

[[nodiscard]] bool ValidCamera(const internal::RenderView& view) noexcept {
  constexpr float kMaximumFov{179.0F};
  constexpr float kAxisTolerance{0.02F};
  return view.origin.IsFinite() && view.width > 0 && view.height > 0 &&
         view.horizontalFov > 0.0F && view.horizontalFov < kMaximumFov &&
         view.verticalFov > 0.0F && view.verticalFov < kMaximumFov &&
         std::ranges::all_of(
             view.axis.axes,
             [](const math::Vec3& axis) {
               return axis.IsUnitLength(kAxisTolerance);
             });
}

void Include(math::ScreenRect& rect, const math::Vec3& point,
             const Projection& projection) noexcept {
  const float kHorizontal{point.y * projection.horizontalScale / point.x};
  const float kVertical{point.z * projection.verticalScale / point.x};
  const float kScreenX{projection.left +
                       (projection.width * math::kHalf * (1.0F - kHorizontal))};
  const float kScreenY{projection.top +
                       (projection.height * math::kHalf * (1.0F - kVertical))};
  rect.left = std::min(rect.left, kScreenX);
  rect.right = std::max(rect.right, kScreenX);
  rect.top = std::min(rect.top, kScreenY);
  rect.bottom = std::max(rect.bottom, kScreenY);
}

[[nodiscard]] std::array<math::Vec3, math::kAabbCorners> CameraCorners(
    const EspEntity& entity, const internal::RenderView& view) noexcept {
  std::array<math::Vec3, math::kAabbCorners> corners{};
  for (std::size_t index{}; index < corners.size(); ++index) {
    const math::Vec3 kLocal{entity.bounds.Corner(index)};
    const math::Vec3 kWorld{entity.origin + entity.axis.axes.at(0) * kLocal.x +
                            entity.axis.axes.at(1) * kLocal.y +
                            entity.axis.axes.at(2) * kLocal.z};
    corners.at(index) = view.axis.Project(kWorld - view.origin);
  }
  return corners;
}

void ClipEdges(math::ScreenRect& rect,
               const std::array<math::Vec3, math::kAabbCorners>& corners,
               const Projection& projection) noexcept {
  for (const auto& edge : kEdges) {
    const auto& first{corners.at(edge.at(0))};
    const auto& second{corners.at(edge.at(1))};
    if ((first.x >= kNearPlane) == (second.x >= kNearPlane)) {
      continue;
    }
    const float kFraction{(kNearPlane - first.x) / (second.x - first.x)};
    math::Vec3 crossing{first + (second - first) * kFraction};
    crossing.x = kNearPlane;
    Include(rect, crossing, projection);
  }
}

}  // namespace

std::optional<math::ScreenRect> ProjectEntity(const EspEntity& entity,
                                              const internal::RenderView& view,
                                              float width,
                                              float height) noexcept {
  if (!ValidCamera(view) || !entity.bounds.IsValid(kMaximumBoundsSpan) ||
      !entity.origin.IsFinite() || !(width > 0.0F) || !(height > 0.0F)) {
    return std::nullopt;
  }
  const Projection kProjection{
      .left = static_cast<float>(view.x) * width / kVirtualWidth,
      .top = static_cast<float>(view.y) * height / kVirtualHeight,
      .width = static_cast<float>(view.width) * width / kVirtualWidth,
      .height = static_cast<float>(view.height) * height / kVirtualHeight,
      .horizontalScale = 1.0F / std::tan(math::HalfAngle(view.horizontalFov)),
      .verticalScale = 1.0F / std::tan(math::HalfAngle(view.verticalFov))};
  math::ScreenRect rect{.left = std::numeric_limits<float>::max(),
                        .top = std::numeric_limits<float>::max(),
                        .right = std::numeric_limits<float>::lowest(),
                        .bottom = std::numeric_limits<float>::lowest()};
  const auto kCorners{CameraCorners(entity, view)};
  for (const auto& corner : kCorners) {
    if (!corner.IsFinite()) {
      return std::nullopt;
    }
    if (corner.x >= kNearPlane) {
      Include(rect, corner, kProjection);
    }
  }
  ClipEdges(rect, kCorners, kProjection);
  rect.left = std::max(rect.left, 0.0F);
  rect.top = std::max(rect.top, 0.0F);
  rect.right = std::min(rect.right, width);
  rect.bottom = std::min(rect.bottom, height);
  return rect.right > rect.left && rect.bottom > rect.top ? std::optional{rect}
                                                          : std::nullopt;
}

}  // namespace rgf::integrations::doom3
