#pragma once

#include <expected>
#include <system_error>

namespace integrations::doom3 {

[[nodiscard]] std::expected<void, std::error_code> Run();

}  // namespace integrations::doom3
