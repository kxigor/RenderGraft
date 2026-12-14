add_gtest(process_unit
  SOURCES
    memory_unit.cpp
    reader_unit.cpp
    error_unit.cpp
  LIBRARIES rgf::process rgf::math
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
