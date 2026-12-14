add_subdirectory(fc3)

if(WIN32)
  add_subdirectory(doom3)
  add_subdirectory(telegram)
  if(TARGET rgf_integrations_talos)
    add_subdirectory(talos)
  endif()
endif()
