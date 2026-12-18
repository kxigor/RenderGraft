set(rgf_unit_timeout 30)
set(rgf_unit_dir "${CMAKE_CURRENT_SOURCE_DIR}")

add_subdirectory(core)
add_subdirectory(math)
add_subdirectory(integrations)

if(WIN32)
  add_subdirectory(win)
  add_subdirectory(module)
  add_subdirectory(app)
endif()

if(WIN32 OR LINUX)
  add_subdirectory(hook)
  add_subdirectory(process)
  add_subdirectory(remote)
endif()

if(TARGET rgf::render::vulkan)
  add_subdirectory(ui)
  add_subdirectory(render)
endif()
