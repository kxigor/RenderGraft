add_gtest(aimbot_unit
  SOURCES
    aimbot_unit.cpp
  LIBRARIES rgf::aimbot
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
