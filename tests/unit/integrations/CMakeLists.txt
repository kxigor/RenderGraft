add_subdirectory(fc3)

if(WIN32)
  add_subdirectory(doom3)
  add_subdirectory(telegram)
endif()

if(TARGET rgf::integrations::talos::view)
  add_subdirectory(talos)
endif()
