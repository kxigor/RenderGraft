set(RGF_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/imgui")

if(NOT EXISTS "${RGF_IMGUI_DIR}/imgui.cpp")
  message(FATAL_ERROR
    "third_party/imgui is empty: the submodule has not been checked out.\n"
    "  git submodule update --init --recursive")
endif()

add_library(rgf_imgui_core STATIC
  ${RGF_IMGUI_DIR}/imgui.cpp
  ${RGF_IMGUI_DIR}/imgui_draw.cpp
  ${RGF_IMGUI_DIR}/imgui_tables.cpp
  ${RGF_IMGUI_DIR}/imgui_widgets.cpp
  ${RGF_IMGUI_DIR}/imgui_demo.cpp
)
add_library(rgf::imgui::core ALIAS rgf_imgui_core)
target_compile_features(rgf_imgui_core PUBLIC cxx_std_23)
target_include_directories(rgf_imgui_core SYSTEM PUBLIC
  $<BUILD_INTERFACE:${RGF_IMGUI_DIR}>
)

function(rgf_add_imgui_backend name)
  set(target rgf_imgui_${name})
  add_library(${target} STATIC
    ${RGF_IMGUI_DIR}/backends/imgui_impl_${name}.cpp
  )
  add_library(rgf::imgui::${name} ALIAS ${target})
  target_include_directories(${target} SYSTEM PUBLIC
    $<BUILD_INTERFACE:${RGF_IMGUI_DIR}/backends>
  )
  target_link_libraries(${target} PUBLIC rgf::imgui::core ${ARGN})
endfunction()

if(WIN32)
  rgf_add_imgui_backend(win32 dwmapi)
  target_compile_definitions(rgf_imgui_win32 PUBLIC IMGUI_IMPL_WIN32_DISABLE_GAMEPAD)
  rgf_add_imgui_backend(dx11 d3d11 d3dcompiler)
  rgf_add_imgui_backend(opengl2 opengl32)

  add_library(imgui INTERFACE)
  add_library(rgf::imgui ALIAS imgui)
  target_link_libraries(imgui INTERFACE rgf::imgui::win32 rgf::imgui::dx11)
elseif(LINUX AND NOT TARGET Vulkan::Headers)
  find_package(VulkanHeaders 1.4.321 QUIET CONFIG GLOBAL)
endif()

if(NOT TARGET Vulkan::Headers)
  include(FetchContent)
  FetchContent_Declare(rgf_vulkan_headers
    URL https://codeload.github.com/KhronosGroup/Vulkan-Headers/tar.gz/refs/tags/v1.4.321
    URL_HASH SHA256=7c1874f9186d9e7d5245e279cdccaa77a66ed8f52871b428630aeb771dc7623c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM
  )
  FetchContent_MakeAvailable(rgf_vulkan_headers)
endif()

rgf_add_imgui_backend(vulkan Vulkan::Headers)
target_compile_definitions(rgf_imgui_vulkan PUBLIC IMGUI_IMPL_VULKAN_NO_PROTOTYPES)

if(LINUX)
  set_target_properties(rgf_imgui_core rgf_imgui_vulkan PROPERTIES
    POSITION_INDEPENDENT_CODE ON
  )
endif()
