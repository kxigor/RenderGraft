#pragma once

#include <expected>
#include <rgf/core/cast.hpp>
#include <system_error>
#include <type_traits>

namespace rgf::hook {

template <typename Fn>
concept SlotFunction =
    std::is_pointer_v<Fn> && std::is_function_v<std::remove_pointer_t<Fn>> &&
    sizeof(Fn) == sizeof(void*);

class Hook {
 public:
  Hook(const Hook&) = delete;
  Hook& operator=(const Hook&) = delete;

  Hook(Hook&&) = delete;
  Hook& operator=(Hook&&) = delete;

  virtual ~Hook() = default;

  template <SlotFunction Fn>
  [[nodiscard]] std::expected<void, std::error_code> SetDetour(
      Fn detour) noexcept {
    return SetDetourRaw(core::PointerCast<void*>(detour));
  }

  template <SlotFunction Fn>
  [[nodiscard]] Fn Original() const noexcept {
    return core::PointerCast<Fn>(OriginalRaw());
  }

  [[nodiscard]] virtual std::expected<void, std::error_code>
  Enable() noexcept = 0;

  [[nodiscard]] virtual std::expected<void, std::error_code>
  Disable() noexcept = 0;

 protected:
  Hook() = default;

 private:
  [[nodiscard]] virtual std::expected<void, std::error_code> SetDetourRaw(
      void* detour) noexcept = 0;

  [[nodiscard]] virtual void* OriginalRaw() const noexcept = 0;
};

}  // namespace rgf::hook
