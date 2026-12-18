add_library(rgf_render_vulkan STATIC
  error.cpp
  loader.cpp
  device.cpp
  frames.cpp
  overlay.cpp
)
add_library(rgf::render::vulkan ALIAS rgf_render_vulkan)
target_link_libraries(rgf_render_vulkan
  PUBLIC Vulkan::Headers rgf::render::frame
  PRIVATE rgf::imgui::vulkan rgf_render_imgui rgf::core
)
if(WIN32)
  target_link_libraries(rgf_render_vulkan PRIVATE rgf::win)
else()
  target_link_libraries(rgf_render_vulkan PRIVATE ${CMAKE_DL_LIBS})
endif()
rgf_configure_library(rgf_render_vulkan)
