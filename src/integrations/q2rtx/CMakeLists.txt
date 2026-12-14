add_library(rgf_integrations_q2rtx STATIC
  q2rtx.cpp
)
add_library(rgf::integrations::q2rtx ALIAS rgf_integrations_q2rtx)

target_link_libraries(rgf_integrations_q2rtx PUBLIC rgf::process rgf::hook rgf::math)
rgf_configure_library(rgf_integrations_q2rtx)
