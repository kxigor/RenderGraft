add_library(rgf_module STATIC entry.cpp)
add_library(rgf::module ALIAS rgf_module)

target_link_libraries(rgf_module PRIVATE rgf::win)
rgf_configure_library(rgf_module)
