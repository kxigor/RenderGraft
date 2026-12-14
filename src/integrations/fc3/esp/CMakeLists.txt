add_library(rgf_esp_palette OBJECT palette.cpp)
target_include_directories(rgf_esp_palette PRIVATE "${rgf_fc3_dir}")
target_link_libraries(rgf_esp_palette PRIVATE rgf::math)
rgf_configure_library(rgf_esp_palette)

add_library(rgf_esp STATIC
  visibility.cpp
  draw_entities.cpp
  draw_overlay.cpp
  panel_world.cpp
  panel_entities.cpp
  panel_pools.cpp
  esp.cpp
)
add_library(rgf::integrations::fc3::esp ALIAS rgf_esp)
add_library(rgf::esp ALIAS rgf_esp)

target_include_directories(rgf_esp PRIVATE "${rgf_fc3_dir}")
target_link_libraries(rgf_esp
  PUBLIC rgf::render::frame
  PRIVATE rgf_esp_palette rgf::integrations::fc3::settings rgf::math
          rgf::integrations::fc3 rgf::imgui::core
)
rgf_configure_library(rgf_esp)
