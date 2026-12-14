add_gtest(config_unit
  SOURCES settings_unit.cpp
  LIBRARIES rgf::integrations::fc3::settings
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

if(NOT WIN32)
  return()
endif()

add_gtest(aimbot_unit
  SOURCES aimbot_unit.cpp
  LIBRARIES rgf::integrations::fc3::aimbot
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

add_gtest(fc3_unit
  SOURCES
    census_unit.cpp
    snapshot_unit.cpp
    handoff_unit.cpp
    bones_unit.cpp
    entity_unit.cpp
    kind_unit.cpp
    error_unit.cpp
  LIBRARIES rgf::integrations::fc3
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
