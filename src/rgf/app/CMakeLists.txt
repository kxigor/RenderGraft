add_library(rgf_app_support STATIC
  detour_guard.cpp
  internal/self_module.cpp
  log.cpp
)
add_library(rgf::app::support ALIAS rgf_app_support)
target_link_libraries(rgf_app_support PRIVATE rgf::core rgf::win)
rgf_configure_library(rgf_app_support)

add_library(rgf_app STATIC
  app.cpp
  fault.cpp
)
add_library(rgf::app ALIAS rgf_app)
target_link_libraries(rgf_app
  PUBLIC rgf::app::support rgf::hook
  PRIVATE rgf::render rgf::win rgf::core
          rgf::integrations::fc3::menu rgf::integrations::fc3::settings
)
rgf_configure_library(rgf_app)
