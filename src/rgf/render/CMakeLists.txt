add_library(rgf_render_frame INTERFACE)
add_library(rgf::render::frame ALIAS rgf_render_frame)
rgf_configure_library(rgf_render_frame)

add_subdirectory(dxgi)
add_subdirectory(opengl)
add_subdirectory(vulkan)

add_library(rgf_render INTERFACE)
add_library(rgf::render ALIAS rgf_render)
target_link_libraries(rgf_render INTERFACE rgf::render::dxgi rgf::render::opengl)
