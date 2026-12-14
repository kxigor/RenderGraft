add_gtest(ui_unit
  SOURCES labelled_box_unit.cpp menu_unit.cpp
  LIBRARIES rgf::ui rgf::imgui::core
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
