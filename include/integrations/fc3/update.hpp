#pragma once

#include <rgf/core/calling_convention.hpp>
#include <rgf/hook/hook.hpp>

namespace integrations::fc3 {

using RunAllGroupFn = void(RGF_ENGINE_CALL*)(void* scheduler);

[[nodiscard]] void** RunAllGroupSlot() noexcept;

class UpdateBinding {
 public:
  explicit UpdateBinding(const rgf::hook::Hook& hook) noexcept;

  UpdateBinding(const UpdateBinding&) = delete;
  UpdateBinding& operator=(const UpdateBinding&) = delete;

  UpdateBinding(UpdateBinding&&) = delete;
  UpdateBinding& operator=(UpdateBinding&&) = delete;

  ~UpdateBinding();
};

[[nodiscard]] RunAllGroupFn OriginalRunAllGroup() noexcept;

}  // namespace integrations::fc3
