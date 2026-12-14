add_gtest(render_unit
  SOURCES
    probe_unit.cpp
    present_hook_unit.cpp
    opengl_overlay_unit.cpp
  LIBRARIES rgf::render rgf::imgui::core
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT 60
)
