add_library(rgf_integrations_talos STATIC
  talos.cpp
  internal/report.cpp
  module.cpp
  menu.cpp
  scene.cpp
  projection.cpp
  esp.cpp
)
add_library(rgf::integrations::talos ALIAS rgf_integrations_talos)
target_link_libraries(rgf_integrations_talos
  PUBLIC rgf::hook rgf::math rgf::render::vulkan
  PRIVATE rgf::app::support rgf::win rgf::process rgf::core
          rgf::imgui::core rgf::ui
)
rgf_configure_library(rgf_integrations_talos)
