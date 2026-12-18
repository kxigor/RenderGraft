add_gtest(talos_unit
  SOURCES projection_unit.cpp esp_unit.cpp view_unit.cpp
  LIBRARIES rgf::integrations::talos::view rgf::imgui::core
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

if(TARGET rgf_talos_input)
  add_gtest(talos_input_unit
    SOURCES linux/menu_unit.cpp
    LIBRARIES rgf_talos_input rgf::imgui::core
    INCLUDE_DIRECTORIES "${rgf_unit_dir}"
    PROPERTIES TIMEOUT ${rgf_unit_timeout}
  )
endif()

if(TARGET rgf_talos_scene)
  add_gtest(talos_scene_unit
    SOURCES scene_unit.cpp
    LIBRARIES rgf::integrations::talos::scene
    INCLUDE_DIRECTORIES "${rgf_unit_dir}" "${PROJECT_SOURCE_DIR}/src/integrations/talos"
    PROPERTIES TIMEOUT ${rgf_unit_timeout}
  )
  if(LINUX)
    target_sources(talos_scene_unit PRIVATE linux/scene_unit.cpp)
  endif()
endif()
