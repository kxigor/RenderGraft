#include <integrations/fc3/adapter.hpp>
#include <integrations/fc3/session.hpp>

#include "adapter/farcry3.hpp"

namespace integrations::fc3 {

void Run() noexcept {
  adapter::FarCry3 game{};
  rgf::app::Run(game);
}

}  // namespace integrations::fc3
