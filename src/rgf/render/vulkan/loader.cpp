#include "loader.hpp"

#include <utility>

#ifdef _WIN32
#include <bit>
#include <cstdint>
#include <rgf/win/error.hpp>
#else
#include <dlfcn.h>

#include <rgf/core/cast.hpp>
#endif

namespace rgf::render::vulkan {

std::expected<Loader, std::error_code> Loader::Open() noexcept {
#ifdef _WIN32
  auto library{win::Library::LoadSystem(L"vulkan-1.dll")};
  if (!library) {
    return std::unexpected{library.error()};
  }
  const auto kEntry{GetProcAddress(library->Get(), "vkGetInstanceProcAddr")};
  if (kEntry == nullptr) {
    return std::unexpected{win::LastError()};
  }
  const auto kAddress{std::bit_cast<std::uintptr_t>(kEntry)};
  return Loader{std::move(*library),
                std::bit_cast<PFN_vkGetInstanceProcAddr>(kAddress)};
#else
  Library library{dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL), dlclose};
  if (!library) {
    return std::unexpected{std::make_error_code(std::errc::not_supported)};
  }
  auto* const kEntry{dlsym(library.get(), "vkGetInstanceProcAddr")};
  if (kEntry == nullptr) {
    return std::unexpected{
        std::make_error_code(std::errc::function_not_supported)};
  }
  return Loader{std::move(library),
                core::PointerCast<GetInstanceProcAddrFn>(kEntry)};
#endif
}

Loader::Loader(Library library, PFN_vkGetInstanceProcAddr resolve) noexcept
    : library_{std::move(library)}, kResolve_{resolve} {}

PFN_vkGetInstanceProcAddr Loader::Get() const noexcept {
#ifdef _WIN32
  return library_.Get() != nullptr ? kResolve_ : nullptr;
#else
  return library_ ? kResolve_ : nullptr;
#endif
}

}  // namespace rgf::render::vulkan
