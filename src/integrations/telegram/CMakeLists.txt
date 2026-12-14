add_library(rgf_integrations_telegram STATIC
  internal/build.hpp
  internal/peer.cpp
  internal/report.cpp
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

if(RGF_BUILD_DLL)
  add_library(rgf_integrations_telegram_adapter OBJECT
    adapter.cpp
    internal/diagnostics.cpp
  )
  add_library(rgf::integrations::telegram::adapter ALIAS rgf_integrations_telegram_adapter)

  set(RGF_TELEGRAM_MASKED_USER_ID "0" CACHE STRING "Telegram user ID whose message content is masked (0 means unconfigured)")
  string(LENGTH "${RGF_TELEGRAM_MASKED_USER_ID}" maskedUserIdLength)
  if(NOT RGF_TELEGRAM_MASKED_USER_ID MATCHES "^(0|[1-9][0-9]*)$"
      OR maskedUserIdLength GREATER 15
      OR RGF_TELEGRAM_MASKED_USER_ID GREATER 281474976710655)
    message(FATAL_ERROR "RGF_TELEGRAM_MASKED_USER_ID must be a decimal user ID from 1 to 281474976710655, or 0 when unconfigured.")
  endif()
  target_compile_definitions(rgf_integrations_telegram_adapter PRIVATE
    RGF_TELEGRAM_MASKED_USER_ID=${RGF_TELEGRAM_MASKED_USER_ID}ULL
  )

  target_link_libraries(rgf_integrations_telegram_adapter PRIVATE
    rgf::integrations::telegram rgf::win psapi
  )
  rgf_configure_library(rgf_integrations_telegram_adapter)
endif()
