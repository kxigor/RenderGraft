add_gtest(app_unit
  SOURCES
    scoped_hooks_unit.cpp
  LIBRARIES rgf::app
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
