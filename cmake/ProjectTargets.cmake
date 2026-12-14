include_guard()

function(rgf_apply_project_options target)
  foreach(option_target IN ITEMS project_options project_sanitizers project_coverage)
    if(TARGET ${option_target})
      target_link_libraries(${target} PRIVATE ${option_target})
    endif()
  endforeach()
endfunction()

function(rgf_configure_library target)
  get_target_property(target_type ${target} TYPE)
  if(target_type STREQUAL "INTERFACE_LIBRARY")
    set(scope INTERFACE)
  else()
    set(scope PUBLIC)
    rgf_apply_project_options(${target})
  endif()

  target_compile_features(${target} ${scope} cxx_std_23)
  target_include_directories(${target} ${scope}
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
  )
endfunction()
