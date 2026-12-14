add_gtest(config_unit
  SOURCES
    config_unit.cpp
  LIBRARIES rgf::config
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
