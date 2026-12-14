add_library(rgf_config STATIC settings.cpp)
add_library(rgf::integrations::fc3::settings ALIAS rgf_config)
add_library(rgf::config ALIAS rgf_config)
rgf_configure_library(rgf_config)

if(NOT WIN32)
  return()
endif()

add_library(rgf_menu STATIC
  menu/input.cpp
  menu/view.cpp
)
add_library(rgf::integrations::fc3::menu ALIAS rgf_menu)
add_library(rgf::menu ALIAS rgf_menu)
target_link_libraries(rgf_menu PRIVATE
  rgf::integrations::fc3::settings rgf::imgui::win32
)
rgf_configure_library(rgf_menu)

add_library(rgf_app STATIC
  internal/fault_logger.cpp
  session.cpp
)
add_library(rgf::integrations::fc3::session ALIAS rgf_app)
add_library(rgf::app ALIAS rgf_app)
target_link_libraries(rgf_app
  PUBLIC rgf::app::support rgf::hook rgf::render::frame
  PRIVATE rgf::render::dxgi rgf::win rgf::core
          rgf::integrations::fc3::menu rgf::integrations::fc3::settings
)
rgf_configure_library(rgf_app)

add_library(rgf_integrations_fc3 STATIC
  internal/module.cpp
  camera.cpp
  internal/kind.cpp
  internal/class_registry.cpp
  internal/components.cpp
  internal/entity.cpp
  internal/agent.cpp
  internal/pawn.cpp
  internal/bones.cpp
  census.cpp
  update.cpp
  snapshot.cpp
  error.cpp
  weapon.cpp
  trace.cpp
  reach.cpp
)
add_library(rgf::integrations::fc3 ALIAS rgf_integrations_fc3)

target_link_libraries(rgf_integrations_fc3
  PUBLIC rgf::core rgf::process rgf::hook rgf::math
)
rgf_configure_library(rgf_integrations_fc3)

set(rgf_fc3_dir "${CMAKE_CURRENT_SOURCE_DIR}")
add_subdirectory(aimbot)
add_subdirectory(esp)

if(RGF_BUILD_DLL)
  add_library(rgf_integrations_fc3_adapter OBJECT
    adapter.cpp
    adapter/farcry3.cpp
    adapter/target.cpp
    adapter/assist.cpp
    adapter/steady.cpp
    adapter/probe.cpp
  )
  add_library(rgf::integrations::fc3::adapter ALIAS rgf_integrations_fc3_adapter)
  target_include_directories(rgf_integrations_fc3_adapter PRIVATE "${rgf_fc3_dir}")
  target_link_libraries(rgf_integrations_fc3_adapter PRIVATE
    rgf::integrations::fc3::aimbot rgf::integrations::fc3::session
    rgf::integrations::fc3 rgf::integrations::fc3::esp
    rgf::integrations::fc3::settings rgf::app::support
    rgf::core rgf::hook rgf::process rgf::math rgf::win
  )
  rgf_configure_library(rgf_integrations_fc3_adapter)
endif()
