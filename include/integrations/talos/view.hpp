#pragma once

#include <integrations/talos/settings.hpp>
#include <rgf/ui/menu.hpp>

namespace integrations::talos {

void DrawStatus() noexcept;
void DrawMenu(Settings& settings,
              rgf::ui::MenuFooter footer = {.button = "Stop overlay"}) noexcept;

}  // namespace integrations::talos
