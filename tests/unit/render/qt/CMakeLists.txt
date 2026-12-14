add_gtest(qt_unit
  SOURCES
    raster_image_hook_unit.cpp
    raster_text_hook_unit.cpp
    widget_paint_engine_unit.cpp
    widget_updater_unit.cpp
  LIBRARIES rgf::render::qt rgf::core
  INCLUDE_DIRECTORIES
    "${rgf_unit_dir}"
    "${PROJECT_SOURCE_DIR}/src/rgf/render/qt"
)
