add_library(rgf_module STATIC)
add_library(rgf::module ALIAS rgf_module)

if(WIN32)
  target_sources(rgf_module PRIVATE entry.cpp)
  target_link_libraries(rgf_module PRIVATE rgf::win)
elseif(LINUX)
  target_sources(rgf_module PRIVATE linux_entry.cpp)
endif()

rgf_configure_library(rgf_module)
