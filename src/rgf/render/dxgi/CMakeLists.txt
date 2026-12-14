add_library(rgf_render_dxgi STATIC
  probe.cpp
  present_hook.cpp
  overlay.cpp
)
add_library(rgf::render::dxgi ALIAS rgf_render_dxgi)
target_link_libraries(rgf_render_dxgi
  PUBLIC rgf::render::frame rgf::hook
  PRIVATE rgf::win rgf::core d3d11 dxguid rgf::imgui::win32 rgf::imgui::dx11
)
rgf_configure_library(rgf_render_dxgi)
