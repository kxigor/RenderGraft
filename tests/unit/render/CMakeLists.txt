add_gtest(render_imgui_unit
  SOURCES internal/gui_context_unit.cpp
  LIBRARIES rgf_render_imgui
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

add_gtest(render_vulkan_unit
  SOURCES vulkan/overlay_unit.cpp vulkan/error_unit.cpp
  LIBRARIES rgf::render::vulkan
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

if(WIN32)
  add_subdirectory(qt)
  add_gtest(render_unit
    SOURCES
      dxgi/probe_unit.cpp
      dxgi/present_hook_unit.cpp
      opengl/overlay_unit.cpp
    LIBRARIES rgf::render rgf::imgui::core
    INCLUDE_DIRECTORIES "${rgf_unit_dir}" "${PROJECT_SOURCE_DIR}/src/rgf/render/opengl"
    PROPERTIES TIMEOUT 60
  )
endif()
