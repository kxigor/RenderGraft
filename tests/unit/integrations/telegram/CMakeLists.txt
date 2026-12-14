add_gtest(telegram_unit
  SOURCES
    avatar_hook_unit.cpp
    history_image_hook_unit.cpp
    message_info_unit.cpp
    message_sender_filter_unit.cpp
    message_render_hook_unit.cpp
    raster_marker_unit.cpp
    render_target_unit.cpp
  LIBRARIES rgf::integrations::telegram rgf::core
  INCLUDE_DIRECTORIES
    "${rgf_unit_dir}"
    "${PROJECT_SOURCE_DIR}/src/rgf/render/qt"
    "${PROJECT_SOURCE_DIR}/src/integrations/telegram"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
