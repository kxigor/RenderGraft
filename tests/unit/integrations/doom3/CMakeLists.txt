add_gtest(doom3_unit
  SOURCES
    aim_unit.cpp
    projection_unit.cpp
    menu_unit.cpp
  LIBRARIES rgf::integrations::doom3 rgf::imgui project_options project_sanitizers project_coverage
  PROPERTIES TIMEOUT 30
)
