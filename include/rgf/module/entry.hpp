#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

namespace rgf::module {

using AttachCallback = void (*)();

#ifdef _WIN32
[[nodiscard]] BOOL DllEntry(HMODULE self, DWORD reason,
                            AttachCallback onAttach) noexcept;
#else
[[nodiscard]] bool StartModule(AttachCallback onAttach) noexcept;
#endif

}  // namespace rgf::module
