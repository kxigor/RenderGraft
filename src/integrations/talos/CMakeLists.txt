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

add_library(rgf_integrations_talos STATIC)
add_library(rgf::integrations::talos ALIAS rgf_integrations_talos)
target_link_libraries(rgf_integrations_talos
  PUBLIC rgf::hook rgf::integrations::talos::view rgf::render::vulkan
  PRIVATE rgf::app::support rgf::process rgf::core
)

if(WIN32)
  target_sources(rgf_integrations_talos PRIVATE
    talos.cpp
    internal/report.cpp
    module.cpp
    menu.cpp
    scene.cpp
  )
  target_link_libraries(rgf_integrations_talos PRIVATE
    rgf::win
    rgf::imgui::core
  )
elseif(LINUX)
  target_sources(rgf_integrations_talos PRIVATE
    linux_module.cpp
    linux_talos.cpp
  )
  target_link_libraries(rgf_integrations_talos PRIVATE ${CMAKE_DL_LIBS})
endif()

rgf_configure_library(rgf_integrations_talos)
