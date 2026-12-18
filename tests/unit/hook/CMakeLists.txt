add_gtest(hook_unit
  SOURCES
    vtable_unit.cpp
    error_unit.cpp
  LIBRARIES rgf::hook rgf::core
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

if(WIN32)
  target_sources(hook_unit PRIVATE
    vmt_hook_unit.cpp
    inline_hook_unit.cpp
    wnd_proc_hook_unit.cpp
  )
  target_link_libraries(hook_unit PRIVATE rgf::win)
elseif(LINUX)
  target_sources(hook_unit PRIVATE linux_vmt_hook_unit.cpp)
  target_link_libraries(hook_unit PRIVATE rgf::process)
endif()
