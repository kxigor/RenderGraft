add_library(rgf_menu STATIC
  menu.cpp
)
add_library(rgf::menu ALIAS rgf_menu)

target_link_libraries(rgf_menu PUBLIC rgf::integrations::fc3::settings)
target_link_libraries(rgf_menu PRIVATE rgf::render rgf::imgui::win32)
rgf_configure_library(rgf_menu)
