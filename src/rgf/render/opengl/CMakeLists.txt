add_library(rgf_render_opengl STATIC
  context.cpp
  overlay.cpp
  swap_hook.cpp
)
add_library(rgf::render::opengl ALIAS rgf_render_opengl)
target_link_libraries(rgf_render_opengl
  PUBLIC rgf::render::frame rgf::hook
  PRIVATE rgf::win opengl32 rgf::imgui::opengl2 rgf_render_imgui
)
rgf_configure_library(rgf_render_opengl)
