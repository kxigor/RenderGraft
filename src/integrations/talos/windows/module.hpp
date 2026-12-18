#pragma once

#include <integrations/talos/module.hpp>
#include <integrations/talos/windows/layout.hpp>

namespace integrations::talos::windows_profile {

[[nodiscard]] Set2DProjectionFn Set2DProjection(const Module& module) noexcept;
[[nodiscard]] InputMessageFn InputMessage(const Module& module) noexcept;
[[nodiscard]] std::expected<void, std::error_code> ClearInput(
    const Module& module) noexcept;

}  // namespace integrations::talos::windows_profile
