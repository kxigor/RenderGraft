#pragma once

#include <expected>
#include <system_error>

namespace integrations::talos {

[[nodiscard]] std::expected<void, std::error_code> Run();

}  // namespace integrations::talos
