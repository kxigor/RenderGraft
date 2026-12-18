# =========================================================
# rgf::hook  (STATIC)
# =========================================================
# Function-interception primitives. Vtable names the layout of a virtual method
# table and hands out the address of a slot; VmtHook swaps one such slot.

add_library(rgf_hook STATIC
  vtable.cpp
  error.cpp
)
add_library(rgf::hook ALIAS rgf_hook)
target_link_libraries(rgf_hook PUBLIC rgf::core)

if(WIN32)
  target_sources(rgf_hook PRIVATE
    patch.cpp
    held_patch.cpp
    vmt_hook.cpp
    inline_hook.cpp
    instruction.cpp
    paused_threads.cpp
    trampoline.cpp
    wnd_proc_hook.cpp
  )
  # ProtectGuard is an implementation detail of the patching itself, so rgf::win
  # is linked privately.
  target_link_libraries(rgf_hook PRIVATE rgf::win)
elseif(LINUX)
  target_sources(rgf_hook PRIVATE linux_vmt_hook.cpp)
  target_link_libraries(rgf_hook PRIVATE rgf::process)
endif()

rgf_configure_library(rgf_hook)
