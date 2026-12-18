add_library(rgf_talos_view STATIC
  projection.cpp
  esp.cpp
  view.cpp
)
add_library(rgf::integrations::talos::view ALIAS rgf_talos_view)
target_link_libraries(rgf_talos_view
  PUBLIC rgf::math
  PRIVATE rgf::imgui::core rgf::ui
)
rgf_configure_library(rgf_talos_view)

if(NOT (WIN32 OR (LINUX AND TARGET rgf::render::vulkan)))
  return()
endif()

add_library(rgf_talos_scene STATIC scene.cpp)
add_library(rgf::integrations::talos::scene ALIAS rgf_talos_scene)
target_link_libraries(rgf_talos_scene
  PUBLIC rgf::integrations::talos::view rgf::render::frame
  PRIVATE rgf::process rgf::core
)
rgf_configure_library(rgf_talos_scene)

add_library(rgf_integrations_talos STATIC)
add_library(rgf::integrations::talos ALIAS rgf_integrations_talos)
target_link_libraries(rgf_integrations_talos
  PUBLIC rgf::hook rgf::integrations::talos::scene rgf::render::vulkan
  PRIVATE rgf::app::support rgf::process rgf::core
)

if(WIN32)
  target_sources(rgf_integrations_talos PRIVATE
    windows/talos.cpp
    internal/report.cpp
    windows/module.cpp
    windows/menu.cpp
  )
  target_sources(rgf_talos_scene PRIVATE windows/scene.cpp)
  target_link_libraries(rgf_integrations_talos PRIVATE
    rgf::win
    rgf::imgui::core
  )
elseif(LINUX)
  target_sources(rgf_talos_scene PRIVATE linux/scene.cpp)
  find_package(X11 REQUIRED COMPONENTS Xi)
  add_library(rgf_talos_input STATIC linux/menu.cpp)
  target_include_directories(rgf_talos_input PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(rgf_talos_input
    PUBLIC rgf::integrations::talos::view X11::Xi
    PRIVATE rgf::imgui::core
  )
  rgf_configure_library(rgf_talos_input)
  target_sources(rgf_integrations_talos PRIVATE
    linux/module.cpp
    linux/talos.cpp
  )
  target_link_libraries(rgf_integrations_talos PRIVATE
    rgf_talos_input X11::X11 ${CMAKE_DL_LIBS}
  )
endif()

rgf_configure_library(rgf_integrations_talos)
