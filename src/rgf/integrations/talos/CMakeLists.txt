add_library(rgf_integrations_talos STATIC
  talos.cpp
  module.cpp
  menu.cpp
  scene.cpp
  projection.cpp
  esp.cpp
)
add_library(rgf::integrations::talos ALIAS rgf_integrations_talos)
target_link_libraries(rgf_integrations_talos
  PUBLIC rgf::process rgf::hook rgf::render::vulkan
  PRIVATE rgf::app rgf::win rgf::math rgf::imgui::core rgf::esp::draw rgf::core
)
rgf_configure_library(rgf_integrations_talos)
