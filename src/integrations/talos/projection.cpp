#include <algorithm>
#include <cmath>
#include <integrations/talos/projection.hpp>
#include <limits>

namespace integrations::talos {
namespace {

constexpr float kPerspectiveTolerance{0.001F};
constexpr std::size_t kWRow{rgf::math::kOrder - 1};

[[nodiscard]] bool Perspective(const internal::Camera& camera) noexcept {
  return std::fabs(camera.projection.Cell(kWRow, kWRow)) <
             kPerspectiveTolerance &&
         std::fabs(std::fabs(camera.projection.Cell(kWRow, 2)) - 1.0F) <
             kPerspectiveTolerance;
}

[[nodiscard]] bool Finite(const internal::Camera& camera) noexcept {
  return std::ranges::all_of(
             camera.projection.cells,
             [](float value) { return std::isfinite(value); }) &&
         std::ranges::all_of(camera.view, [](double value) {
           return std::isfinite(value) &&
                  std::fabs(value) <= std::numeric_limits<float>::max();
         });
}

}  // namespace

rgf::math::Vec3 CameraOrigin(const internal::Camera& camera) noexcept {
  constexpr std::size_t kTranslationX{3};
  constexpr std::size_t kTranslationY{7};
  constexpr std::size_t kTranslationZ{11};
  constexpr std::size_t kSecondRow{4};
  constexpr std::size_t kThirdRow{8};
  const auto& view{camera.view};
  const auto kCoordinate{[&view](std::size_t column) {
    return static_cast<float>(
        -(view.at(column) * view.at(kTranslationX)) -
        (view.at(kSecondRow + column) * view.at(kTranslationY)) -
        (view.at(kThirdRow + column) * view.at(kTranslationZ)));
  }};
  return rgf::math::Vec3{
      .x = kCoordinate(0), .y = kCoordinate(1), .z = kCoordinate(2)};
}

std::optional<rgf::math::Matrix4> ViewProjection(
    const internal::Camera& camera) noexcept {
  if (!Perspective(camera) || !Finite(camera)) {
    return std::nullopt;
  }
  rgf::math::Matrix4 view{};
  for (std::size_t row{}; row < kWRow; ++row) {
    for (std::size_t column{}; column < rgf::math::kOrder; ++column) {
      view.cells.at((column * rgf::math::kOrder) + row) = static_cast<float>(
          camera.view.at((row * rgf::math::kOrder) + column));
    }
  }
  view.cells.back() = 1.0F;
  rgf::math::Matrix4 projection{};
  for (std::size_t row{}; row < rgf::math::kOrder; ++row) {
    for (std::size_t column{}; column < rgf::math::kOrder; ++column) {
      projection.cells.at((column * rgf::math::kOrder) + row) =
          camera.projection.Cell(row, column);
    }
  }
  return rgf::math::Multiply(view, projection);
}

}  // namespace integrations::talos
