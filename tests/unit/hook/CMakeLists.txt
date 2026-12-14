add_gtest(hook_unit
  SOURCES
    vtable_unit.cpp
    vmt_hook_unit.cpp
    inline_hook_unit.cpp
    wnd_proc_hook_unit.cpp
    error_unit.cpp
  LIBRARIES rgf::hook rgf::win rgf::core
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
