add_gtest(talos_unit
  SOURCES projection_unit.cpp esp_unit.cpp
  LIBRARIES rgf::integrations::talos rgf::imgui::core
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
