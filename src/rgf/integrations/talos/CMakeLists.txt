add_library(rgf_integrations_talos STATIC
  talos.cpp
  module.cpp
  menu.cpp
  scene.cpp
  projection.cpp
  esp.cpp
)
add_library(rgf::integrations::talos ALIAS rgf_integrations_talos)
target_compile_features(rgf_integrations_talos PUBLIC cxx_std_23)
target_include_directories(rgf_integrations_talos PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)
target_link_libraries(rgf_integrations_talos
  PUBLIC rgf::process rgf::hook rgf::render::vulkan
  PRIVATE rgf::app rgf::win rgf::math rgf::imgui rgf::esp::draw
)
foreach(rgf_option IN ITEMS project_options project_sanitizers project_coverage)
  if(TARGET ${rgf_option})
    target_link_libraries(rgf_integrations_talos PRIVATE ${rgf_option})
  endif()
endforeach()
