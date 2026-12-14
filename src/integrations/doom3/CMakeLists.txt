add_library(rgf_integrations_doom3 STATIC
  doom3.cpp
  internal/report.cpp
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
  PUBLIC rgf::core rgf::hook rgf::math
  PRIVATE rgf::app::support rgf::win rgf::process rgf::render::opengl
          rgf::imgui::core rgf::ui
)
rgf_configure_library(rgf_integrations_doom3)
