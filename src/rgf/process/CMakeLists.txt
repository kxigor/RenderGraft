# =========================================================
# rgf::process  (STATIC)
# =========================================================
# Convenient access to the host process from inside it: module bases and reads
# that report an unreadable address instead of faulting. Windows-only, so it is
# added from src/ only under WIN32.

add_library(rgf_process STATIC
  memory.cpp
  scan.cpp
  error.cpp
)
add_library(rgf::process ALIAS rgf_process)
target_link_libraries(rgf_process PRIVATE rgf::core)
rgf_configure_library(rgf_process)
