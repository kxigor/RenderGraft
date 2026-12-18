#pragma once

#include <integrations/talos/module.hpp>

namespace integrations::talos::linux_profile {

[[nodiscard]] rgf::hook::Vtable NextEventTable(const Module& module) noexcept;
[[nodiscard]] rgf::hook::Vtable EventDataTable(const Module& module) noexcept;
[[nodiscard]] rgf::hook::Vtable SceneTable(const Module& module) noexcept;
[[nodiscard]] std::expected<std::uintptr_t, std::error_code> Renderer(
    const Module& module) noexcept;

}  // namespace integrations::talos::linux_profile
