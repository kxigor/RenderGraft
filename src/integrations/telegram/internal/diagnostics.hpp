#pragma once

#include <string_view>

namespace integrations::telegram {

void RunDiagnostics(std::string_view details = {}) noexcept;

}  // namespace integrations::telegram
