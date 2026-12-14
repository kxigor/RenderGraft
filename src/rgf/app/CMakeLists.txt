# =========================================================
# rgf::app  (STATIC)
# =========================================================
add_library(rgf_app STATIC
  app.cpp
  detour_guard.cpp
  fault.cpp
  log.cpp
  module.cpp
)
add_library(rgf::app ALIAS rgf_app)

# A game builds its own hooks with rgf::hook and hands them to ScopedHooks, so
# the hook library is part of what rgf::app's users compile against.
target_link_libraries(rgf_app PUBLIC rgf::hook)
target_link_libraries(rgf_app PRIVATE rgf::render rgf::menu rgf::config rgf::win)
rgf_configure_library(rgf_app)
