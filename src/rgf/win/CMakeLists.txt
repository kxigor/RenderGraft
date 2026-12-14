# =========================================================
# rgf::win  (STATIC)
# =========================================================
# Thin RAII wrappers over raw Win32 resources: ScopedHandle (CloseHandle),
# RemoteMemory (VirtualFreeEx in another process), ProtectGuard (VirtualProtect),
# plus two header-only helpers -- LastError (error.hpp), which turns GetLastError
# into a std::error_code, and ComPtr (com_ptr.hpp), which releases a COM
# interface. General Win32 plumbing, reused by rgf::remote, rgf::hook and the
# injector. Windows-only, so it is added from src/ only under WIN32.

add_library(rgf_win STATIC
  scoped_handle.cpp
  remote_memory.cpp
  protect_guard.cpp
  module_view.cpp
  library.cpp
  windows_hook.cpp
  window.cpp
  window_dispatch.cpp
)
add_library(rgf::win ALIAS rgf_win)

target_link_libraries(rgf_win PRIVATE user32 rgf::core)
rgf_configure_library(rgf_win)
