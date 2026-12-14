# =========================================================
# rgf::aimbot  (STATIC)
# =========================================================
# Where to aim and at whom. Pure geometry over an already-taken snapshot: it
# reads no memory of its own and holds no opinion about who is hostile, so the
# whole of it is testable off the game.

add_library(rgf_aimbot STATIC
  aimbot.cpp
)
add_library(rgf::integrations::fc3::aimbot ALIAS rgf_aimbot)
add_library(rgf::aimbot ALIAS rgf_aimbot)

# The snapshot it scores comes from the game binding, and the geometry from
# rgf::math. Reading the game is somebody else's job.
target_link_libraries(rgf_aimbot PUBLIC rgf::math rgf::integrations::fc3)
rgf_configure_library(rgf_aimbot)
