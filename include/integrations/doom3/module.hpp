#pragma once

#include <windows.h>

#include <cstdint>
#include <expected>
#include <integrations/doom3/internal/layout.hpp>
#include <memory>
#include <system_error>
#include <type_traits>

namespace integrations::doom3 {
namespace internal {

struct ModuleDeleter {
  void operator()(HMODULE module) const noexcept;
};

}  // namespace internal

class Module {
 public:
  [[nodiscard]] static std::expected<Module, std::error_code> Locate();

  Module(const Module&) = delete;
  Module& operator=(const Module&) = delete;
  Module(Module&&) noexcept = default;
  Module& operator=(Module&&) = delete;
  ~Module() = default;

  [[nodiscard]] HMODULE Get() const noexcept;
  [[nodiscard]] std::uintptr_t Base() const noexcept;
  [[nodiscard]] std::expected<bool, std::error_code> Mouse4Held()
      const noexcept;
  [[nodiscard]] std::expected<internal::InputState, std::error_code> Input(
      HWND window) const noexcept;
  void InhibitInput(bool inhibit) const noexcept;
  [[nodiscard]] std::expected<bool, std::error_code> Hostile(
      const internal::Actor* actor,
      const internal::Actor* player) const noexcept;
  [[nodiscard]] internal::DrawGameFn DrawGame() const noexcept;
  [[nodiscard]] internal::UpdateViewAnglesFn UpdateViewAngles() const noexcept;
  [[nodiscard]] internal::UpdateDeltaViewAnglesFn UpdateDeltaViewAngles()
      const noexcept;
  void View(const internal::Actor* actor, rgf::math::Vec3& origin,
            internal::Basis& axis) const noexcept;
  [[nodiscard]] rgf::math::Vec3 Eye(
      const internal::Actor* actor) const noexcept;
  [[nodiscard]] bool CanSee(const internal::Actor* player,
                            const internal::Actor* actor) const noexcept;

 private:
  Module(HMODULE module, std::uintptr_t executable,
         internal::TypeRange aiTypes) noexcept;

  std::unique_ptr<std::remove_pointer_t<HMODULE>, internal::ModuleDeleter>
      module_;
  const std::uintptr_t kExecutable_;
  const internal::TypeRange kAiTypes_;
};

}  // namespace integrations::doom3
