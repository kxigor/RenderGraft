add_gtest(remote_unit
  SOURCES
    remote_lookup_unit.cpp
    error_unit.cpp
  LIBRARIES rgf::remote rgf::win
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)

# Kept in its own binary: it performs a real CreateRemoteThread injection, which
# some endpoint-protection products block and which can in principle hang. A
# failure here does not take the rest of rgf::remote's results with it, and the
# label allows `ctest -LE injection`.
add_gtest(remote_inject_unit
  SOURCES remote_inject_unit.cpp
  LIBRARIES rgf::remote rgf::win
  INCLUDE_DIRECTORIES "${rgf_unit_dir}"
  PROPERTIES TIMEOUT 60 LABELS injection
  EXCLUSIVE
)
