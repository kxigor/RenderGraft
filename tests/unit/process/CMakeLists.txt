add_gtest(process_unit
  SOURCES
    error_unit.cpp
  LIBRARIES rgf::process
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

if(WIN32)
  target_sources(process_unit PRIVATE
    memory_unit.cpp
    reader_unit.cpp
  )
  target_link_libraries(process_unit PRIVATE rgf::math)
elseif(LINUX)
  target_sources(process_unit PRIVATE linux_memory_unit.cpp)
endif()
