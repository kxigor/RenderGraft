# =========================================================
# rgf::config  (STATIC)
# =========================================================
# Settings shared by rgf::menu and rgf::esp: feature toggles, colours, distance
# limits. It exists so neither of those two has to own the other's state. Plain
# data with no Win32 dependency, so it is built on every platform.

add_library(rgf_config STATIC
  config.cpp
)
add_library(rgf::config ALIAS rgf_config)
rgf_configure_library(rgf_config)
