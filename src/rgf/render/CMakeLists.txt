# =========================================================
# rgf::render  (STATIC)
# =========================================================
# The overlay's foundation: owns the swap chain's Present hook, the graphics
# resources and the ImGui context, and offers its users a per-frame drawing
# callback. rgf::menu and rgf::esp are siblings on top of it, neither depending
# on the other. Windows-only, so it is added from src/ only under WIN32.

add_library(rgf_render STATIC
  dxgi/probe.cpp
  dxgi/present_hook.cpp
  dxgi/overlay.cpp
  opengl/context.cpp
  opengl/overlay.cpp
  opengl/swap_hook.cpp
)
add_library(rgf::render ALIAS rgf_render)

add_subdirectory(vulkan)

target_compile_features(rgf_render PUBLIC cxx_std_23)

target_include_directories(rgf_render
  PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)

# The hook objects are held by value in render's own headers, so rgf::hook is
# part of its interface rather than an implementation detail.
target_link_libraries(rgf_render PUBLIC rgf::hook)
target_link_libraries(rgf_render PRIVATE rgf::win)

# D3D11CreateDeviceAndSwapChain lives in d3d11.dll; the probe is the only user.
target_link_libraries(rgf_render PRIVATE d3d11 dxguid opengl32)

# Dear ImGui and its Win32/D3D11 backends, pinned as a submodule (third_party/).
target_link_libraries(rgf_render PRIVATE imgui rgf::imgui::opengl2)

if(TARGET project_options)
  target_link_libraries(rgf_render PRIVATE project_options)
endif()
if(TARGET project_sanitizers)
  target_link_libraries(rgf_render PRIVATE project_sanitizers)
endif()
if(TARGET project_coverage)
  target_link_libraries(rgf_render PRIVATE project_coverage)
endif()
