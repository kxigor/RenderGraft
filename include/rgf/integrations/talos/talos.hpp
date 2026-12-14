#pragma once

#include <expected>
#include <system_error>

namespace rgf::integrations::talos {

[[nodiscard]] std::expected<void, std::error_code> Run();

}  // namespace rgf::integrations::talos
