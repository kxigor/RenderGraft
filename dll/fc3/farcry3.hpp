#pragma once

#include <rgf/app/game.hpp>

namespace rgf::dll {

class FarCry3 final : public app::Game {
 public:
  [[nodiscard]] const char* Name() const noexcept override;

  void InstallHooks(app::ScopedHooks& hooks) override;

  void OnFrame() noexcept override;
};

}  // namespace rgf::dll
