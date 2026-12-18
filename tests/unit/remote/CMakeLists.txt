if(WIN32)
  add_gtest(remote_unit
    SOURCES
      remote_lookup_unit.cpp
      error_unit.cpp
    LIBRARIES rgf::remote rgf::win
    INCLUDE_DIRECTORIES "${rgf_unit_dir}"
    PROPERTIES TIMEOUT ${rgf_unit_timeout}
  )

  # Kept in its own binary: it performs a real CreateRemoteThread injection,
  # which some endpoint-protection products block and which can in principle
  # hang. A failure here does not take the rest of rgf::remote's results with
  # it, and the label allows `ctest -LE injection`.
  add_gtest(remote_inject_unit
    SOURCES remote_inject_unit.cpp
    LIBRARIES rgf::remote rgf::win
    INCLUDE_DIRECTORIES "${rgf_unit_dir}"
    PROPERTIES TIMEOUT 60 LABELS injection
    EXCLUSIVE
  )
elseif(LINUX)
  add_gtest(remote_unit
    SOURCES
      error_unit.cpp
      linux_process_unit.cpp
    LIBRARIES rgf::remote
    INCLUDE_DIRECTORIES "${rgf_unit_dir}"
    PROPERTIES TIMEOUT ${rgf_unit_timeout}
  )

  # Kept in its own binary because it interposes ptrace via -Wl,--wrap=ptrace
  # to deterministically drive signal delivery races and fault injection.
  add_gtest(remote_signals_unit
    SOURCES
      linux_signals_unit.cpp
    LIBRARIES rgf::remote
    LINK_OPTIONS -Wl,--wrap=ptrace
    INCLUDE_DIRECTORIES "${rgf_unit_dir}"
    PROPERTIES TIMEOUT ${rgf_unit_timeout}
    EXCLUSIVE
  )
endif()
