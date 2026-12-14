#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <rgf/integrations/talos/internal/layout.hpp>
#include <rgf/integrations/talos/module.hpp>
#include <rgf/integrations/talos/scene_frame.hpp>
#include <system_error>

namespace rgf::integrations::talos {

struct PlayerWorld {
  std::uintptr_t player{};
  std::uintptr_t world{};
};

class Scene {
 public:
  explicit Scene(const Module& module) noexcept;

  [[nodiscard]] std::expected<std::optional<SceneFrame>, std::error_code>
  Capture(const internal::Renderer* renderer);

 private:
  [[nodiscard]] std::expected<std::optional<PlayerWorld>, std::error_code>
  World();

  const Module& kModule_;
  std::optional<std::uint32_t> playerIndex_;
};

}  // namespace rgf::integrations::talos
