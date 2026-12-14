add_library(rgf_ui STATIC
  labelled_box.cpp
  menu.cpp
)
add_library(rgf::ui ALIAS rgf_ui)
add_library(rgf::esp::draw ALIAS rgf_ui)

target_link_libraries(rgf_ui PUBLIC rgf::math PRIVATE rgf::imgui::core)
rgf_configure_library(rgf_ui)
