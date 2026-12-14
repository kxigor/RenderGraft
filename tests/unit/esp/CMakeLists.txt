add_gtest(esp_unit
  SOURCES
    colour_unit.cpp
  LIBRARIES rgf::esp
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
