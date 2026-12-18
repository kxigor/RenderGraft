add_subdirectory(core)
add_subdirectory(math)

if(WIN32)
  add_subdirectory(win)
  add_subdirectory(module)
  add_subdirectory(hook)
  add_subdirectory(process)
endif()

if(TARGET rgf::imgui::vulkan)
  add_subdirectory(ui)
  add_subdirectory(render)
endif()

if(WIN32)
  add_subdirectory(app)
endif()

if(WIN32 OR LINUX)
  add_subdirectory(remote)
endif()
