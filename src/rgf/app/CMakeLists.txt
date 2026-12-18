add_library(rgf_app_support STATIC
  detour_guard.cpp
  log.cpp
)
add_library(rgf::app::support ALIAS rgf_app_support)
target_link_libraries(rgf_app_support PRIVATE rgf::core)

if(WIN32)
  target_sources(rgf_app_support PRIVATE internal/self_module.cpp)
  target_link_libraries(rgf_app_support PRIVATE rgf::win)
elseif(LINUX)
  target_link_libraries(rgf_app_support PRIVATE ${CMAKE_DL_LIBS})
endif()

rgf_configure_library(rgf_app_support)
