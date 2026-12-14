add_library(rgf_integrations_doom3 STATIC
  doom3.cpp
  module.cpp
  world.cpp
  aim.cpp
  scene.cpp
  projection.cpp
  menu.cpp
  esp.cpp
)
add_library(rgf::integrations::doom3 ALIAS rgf_integrations_doom3)

target_link_libraries(rgf_integrations_doom3
  PUBLIC rgf::process rgf::hook rgf::math
  PRIVATE rgf::app rgf::win rgf::render rgf::imgui::core rgf::esp::draw rgf::core
)
rgf_configure_library(rgf_integrations_doom3)
