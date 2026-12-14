# =========================================================
# rgf::hook  (STATIC)
# =========================================================
# Function-interception primitives. Vtable names the layout of a virtual method
# table and hands out the address of a slot; VmtHook swaps one such slot,
# which is how COM interfaces such as IDXGISwapChain are intercepted; WndProcHook
# replaces a window procedure through SetWindowLongPtrW. Both put back what they
# replaced on destruction. Windows-only, so it is added from src/ only under
# WIN32.

add_library(rgf_hook STATIC
  vtable.cpp
  patch.cpp
  held_patch.cpp
  vmt_hook.cpp
  inline_hook.cpp
  instruction.cpp
  paused_threads.cpp
  trampoline.cpp
  wnd_proc_hook.cpp
  error.cpp
)
add_library(rgf::hook ALIAS rgf_hook)

# ProtectGuard is an implementation detail of the patching itself, so rgf::win
# is linked privately.
target_link_libraries(rgf_hook
  PUBLIC rgf::core
  PRIVATE rgf::win
)
rgf_configure_library(rgf_hook)
