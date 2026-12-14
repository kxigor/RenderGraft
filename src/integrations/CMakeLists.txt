add_subdirectory(fc3)

if(WIN32)
  add_subdirectory(doom3)
  add_subdirectory(telegram)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_subdirectory(talos)
  endif()
endif()
