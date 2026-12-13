add_gtest(render_unit
  SOURCES
    probe_unit.cpp
    present_hook_unit.cpp
    opengl_overlay_unit.cpp
  LIBRARIES rgf::render rgf::imgui project_options project_sanitizers project_coverage
  INCLUDE_DIRECTORIES ${PROJECT_SOURCE_DIR}/tests/unit
  PROPERTIES TIMEOUT 60
)
