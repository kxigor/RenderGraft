#include <rgf/integrations/fc3/adapter.hpp>
#include <rgf/integrations/fc3/session.hpp>

#include "adapter/farcry3.hpp"

namespace rgf::integrations::fc3 {

void Run() noexcept {
  adapter::FarCry3 game{};
  app::Run(game);
}

}  // namespace rgf::integrations::fc3
