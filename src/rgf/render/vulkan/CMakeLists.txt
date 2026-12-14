add_library(rgf_render_vulkan STATIC
  error.cpp
  loader.cpp
  device.cpp
  frames.cpp
  overlay.cpp
)
add_library(rgf::render::vulkan ALIAS rgf_render_vulkan)
target_link_libraries(rgf_render_vulkan
  PUBLIC Vulkan::Headers rgf::win rgf::render::frame
  PRIVATE rgf::imgui::vulkan rgf_render_imgui rgf::core
)
rgf_configure_library(rgf_render_vulkan)
