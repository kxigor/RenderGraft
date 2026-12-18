# =========================================================
# rgf::process  (STATIC)
# =========================================================
# Convenient access to the host process from inside it: module bases and reads
# that report an unreadable address instead of faulting.

add_library(rgf_process STATIC error.cpp)
add_library(rgf::process ALIAS rgf_process)
if(WIN32)
  target_sources(rgf_process PRIVATE
    memory.cpp
    scan.cpp
  )
elseif(LINUX)
  target_sources(rgf_process PRIVATE
    linux_memory.cpp
  )
endif()
target_link_libraries(rgf_process PRIVATE rgf::core)
rgf_configure_library(rgf_process)
