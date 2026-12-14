add_library(rgf_qt STATIC
  raster_canvas.cpp
  raster_image_hook.cpp
  raster_text_hook.cpp
  widget_paint_engine.cpp
  widget_updater.cpp
)
add_library(rgf::render::qt ALIAS rgf_qt)
add_library(rgf::qt ALIAS rgf_qt)

target_link_libraries(rgf_qt PRIVATE rgf::win rgf::core)
rgf_configure_library(rgf_qt)
