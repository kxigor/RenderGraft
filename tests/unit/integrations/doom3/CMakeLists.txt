add_gtest(doom3_unit
  SOURCES
    aim_unit.cpp
    module_unit.cpp
    projection_unit.cpp
    menu_unit.cpp
  LIBRARIES rgf::integrations::doom3 rgf::imgui::core
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
