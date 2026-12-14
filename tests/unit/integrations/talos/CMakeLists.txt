add_gtest(talos_unit
  SOURCES projection_unit.cpp esp_unit.cpp
  LIBRARIES rgf::integrations::talos rgf::imgui project_options project_sanitizers project_coverage
  PROPERTIES TIMEOUT 30
)
