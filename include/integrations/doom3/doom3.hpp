#pragma once

#include <expected>
#include <system_error>

namespace rgf::integrations::doom3 {

[[nodiscard]] std::expected<void, std::error_code> Run();

}  // namespace rgf::integrations::doom3
