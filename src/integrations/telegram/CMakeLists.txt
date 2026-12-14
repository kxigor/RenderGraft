add_library(rgf_integrations_telegram STATIC
  internal/build.hpp
  internal/peer.cpp
  avatar_hook.cpp
  history_image_hook.cpp
  message_info.cpp
  message_sender_filter.cpp
  message_render_hook.cpp
  raster_marker.cpp
  render_probe.cpp
  render_target.cpp
)
add_library(rgf::integrations::telegram ALIAS rgf_integrations_telegram)

target_link_libraries(rgf_integrations_telegram
  PUBLIC rgf::hook rgf::render::qt rgf::win
  PRIVATE rgf::process rgf::core
)
rgf_configure_library(rgf_integrations_telegram)
