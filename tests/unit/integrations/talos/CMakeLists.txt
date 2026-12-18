add_gtest(talos_unit
  SOURCES projection_unit.cpp esp_unit.cpp view_unit.cpp
  LIBRARIES rgf::integrations::talos::view rgf::imgui::core
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
