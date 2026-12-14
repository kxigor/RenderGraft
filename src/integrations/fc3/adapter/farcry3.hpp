#pragma once

#include <integrations/fc3/game.hpp>

namespace integrations::fc3::adapter {

class FarCry3 final : public session::Game {
 public:
  [[nodiscard]] const char* Name() const noexcept override;

  void InstallHooks(rgf::app::ScopedHooks& hooks) override;

  void OnFrame(
      rgf::render::SurfaceSizeCallback& backBufferSize) noexcept override;
};

}  // namespace integrations::fc3::adapter
