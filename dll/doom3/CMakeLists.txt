add_library(rgf_doom3 SHARED
  dllmain.cpp
)
set_target_properties(rgf_doom3 PROPERTIES
  PREFIX ""
  OUTPUT_NAME "rgf_doom3"
)
target_link_libraries(rgf_doom3 PRIVATE
  rgf::module rgf::integrations::doom3 rgf::app::support
)
foreach(rgf_option IN ITEMS project_options project_sanitizers project_coverage)
  if(TARGET ${rgf_option})
    target_link_libraries(rgf_doom3 PRIVATE ${rgf_option})
  endif()
endforeach()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_link_options(rgf_doom3 PRIVATE
    -static
    -static-libgcc
    -static-libstdc++
    -Wl,--exclude-all-symbols
  )
endif()
