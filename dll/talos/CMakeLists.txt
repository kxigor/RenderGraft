add_library(rgf_talos SHARED dllmain.cpp)
set_target_properties(rgf_talos PROPERTIES PREFIX "" OUTPUT_NAME "rgf_talos")
target_link_libraries(rgf_talos PRIVATE
  rgf::module rgf::integrations::talos rgf::app::support
)
foreach(rgf_option IN ITEMS project_options project_sanitizers project_coverage)
  if(TARGET ${rgf_option})
    target_link_libraries(rgf_talos PRIVATE ${rgf_option})
  endif()
endforeach()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_link_options(rgf_talos PRIVATE
    -static -static-libgcc -static-libstdc++ -Wl,--exclude-all-symbols
  )
endif()
