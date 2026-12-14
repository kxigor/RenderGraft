# =========================================================
# rgf::menu  (STATIC)
# =========================================================
# The overlay's user interface, drawn on top of rgf::config. A consumer of
# rgf::render and a sibling of rgf::esp -- the two never reference each other.
# Windows-only, so it is added from src/ only under WIN32.

add_library(rgf_menu STATIC
  menu.cpp
)
add_library(rgf::menu ALIAS rgf_menu)

target_link_libraries(rgf_menu PUBLIC rgf::config)
target_link_libraries(rgf_menu PRIVATE rgf::render rgf::imgui::win32)
rgf_configure_library(rgf_menu)
