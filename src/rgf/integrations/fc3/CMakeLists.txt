add_library(rgf_integrations_fc3 STATIC
  module.cpp
  camera.cpp
  kind.cpp
  class_registry.cpp
  components.cpp
  entity.cpp
  agent.cpp
  pawn.cpp
  bones.cpp
  census.cpp
  update.cpp
  snapshot.cpp
  error.cpp
  weapon.cpp
  trace.cpp
  reach.cpp
)
add_library(rgf::integrations::fc3 ALIAS rgf_integrations_fc3)

target_link_libraries(rgf_integrations_fc3
  PUBLIC rgf::process rgf::hook rgf::math
  PRIVATE rgf::core
)
rgf_configure_library(rgf_integrations_fc3)
