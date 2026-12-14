#pragma once

namespace rgf::app {

class ScopedHooks;

}  // namespace rgf::app

namespace integrations::fc3::session {

class Game {
 public:
  Game(const Game&) = delete;
  Game& operator=(const Game&) = delete;

  Game(Game&&) = delete;
  Game& operator=(Game&&) = delete;

  virtual ~Game() = default;

  [[nodiscard]] virtual const char* Name() const noexcept = 0;

  virtual void InstallHooks(rgf::app::ScopedHooks& hooks) = 0;

  virtual void OnFrame() noexcept = 0;

 protected:
  Game() = default;
};

}  // namespace integrations::fc3::session
