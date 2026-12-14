#pragma once

#include <rgf/app/game.hpp>

namespace integrations::fc3::adapter {

class FarCry3 final : public rgf::app::Game {
 public:
  [[nodiscard]] const char* Name() const noexcept override;

  void InstallHooks(rgf::app::ScopedHooks& hooks) override;

  void OnFrame() noexcept override;
};

}  // namespace integrations::fc3::adapter
