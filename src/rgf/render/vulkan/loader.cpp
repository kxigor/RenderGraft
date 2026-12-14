#include <bit>
#include <cstdint>
#include <rgf/render/vulkan/loader.hpp>
#include <rgf/win/error.hpp>
#include <utility>

namespace rgf::render::vulkan {

std::expected<Loader, std::error_code> Loader::Open() noexcept {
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
}

Loader::Loader(win::Library library, PFN_vkGetInstanceProcAddr resolve) noexcept
    : library_{std::move(library)}, kResolve_{resolve} {}

PFN_vkGetInstanceProcAddr Loader::Get() const noexcept {
  return library_.Get() != nullptr ? kResolve_ : nullptr;
}

}  // namespace rgf::render::vulkan
