add_library(rgf_esp STATIC
  palette.cpp
  draw_entities.cpp
  draw_overlay.cpp
  panel_world.cpp
  panel_entities.cpp
  panel_pools.cpp
  esp.cpp
)
add_library(rgf::integrations::fc3::esp ALIAS rgf_esp)
add_library(rgf::esp ALIAS rgf_esp)

target_link_libraries(rgf_esp PUBLIC rgf::integrations::fc3::settings rgf::math)
target_link_libraries(rgf_esp PRIVATE
  rgf::render::dxgi rgf::integrations::fc3 rgf::imgui::core
)
rgf_configure_library(rgf_esp)
