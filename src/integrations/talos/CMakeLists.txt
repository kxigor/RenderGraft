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

if(NOT WIN32)
  return()
endif()

add_library(rgf_integrations_talos STATIC
  talos.cpp
  internal/report.cpp
  module.cpp
  menu.cpp
  scene.cpp
)
add_library(rgf::integrations::talos ALIAS rgf_integrations_talos)
target_link_libraries(rgf_integrations_talos
  PUBLIC rgf::hook rgf::integrations::talos::view rgf::render::vulkan
  PRIVATE rgf::app::support rgf::win rgf::process rgf::core
          rgf::imgui::core
)
rgf_configure_library(rgf_integrations_talos)
