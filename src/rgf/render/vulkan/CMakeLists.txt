add_library(rgf_render_vulkan STATIC
  error.cpp
  loader.cpp
  device.cpp
  frames.cpp
  overlay.cpp
)
add_library(rgf::render::vulkan ALIAS rgf_render_vulkan)
target_compile_features(rgf_render_vulkan PUBLIC cxx_std_23)
target_include_directories(rgf_render_vulkan PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)
target_link_libraries(rgf_render_vulkan PUBLIC Vulkan::Headers rgf::win rgf::render
  PRIVATE rgf::hook rgf::imgui::vulkan
)
foreach(rgf_option IN ITEMS project_options project_sanitizers project_coverage)
  if(TARGET ${rgf_option})
    target_link_libraries(rgf_render_vulkan PRIVATE ${rgf_option})
  endif()
endforeach()
