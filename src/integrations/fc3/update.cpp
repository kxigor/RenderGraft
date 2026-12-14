#include <bit>
#include <integrations/fc3/update.hpp>
#include <rgf/hook/hook.hpp>

#include "internal/layout/scheduler.hpp"
#include "internal/module.hpp"

namespace integrations::fc3 {

namespace {

[[nodiscard]] const rgf::hook::Hook*& BoundUpdate() noexcept {
  static const rgf::hook::Hook* hook{nullptr};
  return hook;
}

}  // namespace

void** RunAllGroupSlot() noexcept {
  return std::bit_cast<void**>(Resolve(kRunAllGroupSlotAddress));
}

UpdateBinding::UpdateBinding(const rgf::hook::Hook& hook) noexcept {
  BoundUpdate() = &hook;
}

UpdateBinding::~UpdateBinding() { BoundUpdate() = nullptr; }

RunAllGroupFn OriginalRunAllGroup() noexcept {
  const rgf::hook::Hook* const kHook{BoundUpdate()};
  if (kHook == nullptr) {
    return nullptr;
  }

  return kHook->Original<RunAllGroupFn>();
}

}  // namespace integrations::fc3
