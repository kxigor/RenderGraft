# =========================================================
# rgf::remote  (STATIC)
# =========================================================
# Windows DLL-injection helpers: find a process by name and load a library into
# it via the classic CreateRemoteThread + LoadLibraryW technique (Toolhelp +
# remote-thread APIs). Consumed by the injector executable. Windows-only, so it
# is added from src/ only under WIN32.

add_library(rgf_remote STATIC
  remote.cpp
  error.cpp
)
add_library(rgf::remote ALIAS rgf_remote)

# remote.hpp returns an rgf::win::RemoteMemory from StrDupEx, so rgf::win is
# part of this library's public interface and has to propagate to consumers.
target_link_libraries(rgf_remote
  PUBLIC rgf::win
  PRIVATE rgf::core
)
rgf_configure_library(rgf_remote)
