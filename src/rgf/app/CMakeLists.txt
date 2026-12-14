add_library(rgf_app_support STATIC
  detour_guard.cpp
  internal/self_module.cpp
  log.cpp
)
add_library(rgf::app::support ALIAS rgf_app_support)
target_link_libraries(rgf_app_support PRIVATE rgf::core rgf::win)
rgf_configure_library(rgf_app_support)
