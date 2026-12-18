#pragma once

#include <integrations/talos/settings.hpp>

namespace integrations::talos {

void DrawStatus() noexcept;
void DrawMenu(Settings& settings) noexcept;

}  // namespace integrations::talos
