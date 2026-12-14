add_gtest(core_unit
  SOURCES error_unit.cpp
  LIBRARIES rgf::core
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
