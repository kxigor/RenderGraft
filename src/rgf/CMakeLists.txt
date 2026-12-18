add_subdirectory(core)
add_subdirectory(math)

if(WIN32)
  add_subdirectory(win)
endif()

if(WIN32 OR LINUX)
  add_subdirectory(module)
  add_subdirectory(process)
  add_subdirectory(hook)
  add_subdirectory(app)
  add_subdirectory(remote)
endif()

if(TARGET rgf::imgui::vulkan)
  add_subdirectory(ui)
  add_subdirectory(render)
endif()
