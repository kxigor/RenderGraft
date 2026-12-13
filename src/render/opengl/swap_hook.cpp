#include <bit>
#include <cstdint>
#include <rgf/render/opengl/swap_hook.hpp>
#include <rgf/win/error.hpp>

namespace rgf::render::opengl {

std::expected<hook::InlineHook, std::error_code> CreateSwapHook(
    SwapBuffersFn detour) noexcept {
  HMODULE module{};
  if (GetModuleHandleExW(
          /*dwFlags = */ GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
          /*lpModuleName = */ L"gdi32.dll", /*phModule = */ &module) == FALSE) {
    return std::unexpected{win::LastError()};
  }
  const auto kEntry{GetProcAddress(module, "SwapBuffers")};
  if (kEntry == nullptr) {
    return std::unexpected{win::LastError()};
  }
  const auto kAddress{std::bit_cast<std::uintptr_t>(kEntry)};
  return hook::InlineHook::Create(std::bit_cast<SwapBuffersFn>(kAddress),
                                  detour);
}

}  // namespace rgf::render::opengl
