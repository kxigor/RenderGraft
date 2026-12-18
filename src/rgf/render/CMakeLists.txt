add_library(rgf_render_frame INTERFACE)
add_library(rgf::render::frame ALIAS rgf_render_frame)
rgf_configure_library(rgf_render_frame)

add_library(rgf_render_imgui STATIC internal/gui_context.cpp)
target_include_directories(rgf_render_imgui PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
)
target_link_libraries(rgf_render_imgui PUBLIC rgf::imgui::core rgf::render::frame)
rgf_configure_library(rgf_render_imgui)

add_subdirectory(vulkan)

if(WIN32)
  add_subdirectory(dxgi)
  add_subdirectory(opengl)
  add_subdirectory(qt)

  add_library(rgf_render INTERFACE)
  add_library(rgf::render ALIAS rgf_render)
  target_link_libraries(rgf_render INTERFACE rgf::render::dxgi rgf::render::opengl)
endif()
