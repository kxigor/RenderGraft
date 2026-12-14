find_package(Python3 QUIET COMPONENTS Interpreter)
if(NOT Python3_Interpreter_FOUND)
  message(WARNING "Python 3 not found. Skipping format and tidy checks.")
  return()
endif()

function(rgf_find_clang_tool variable tool)
  set(names "${tool}")
  foreach(version RANGE 24 19 -1)
    list(APPEND names "${tool}-${version}")
  endforeach()
  find_program(${variable} NAMES ${names} DOC "Path to ${tool}")
  if(NOT ${variable})
    message(WARNING "${tool} not found. Skipping its check.")
  endif()
endfunction()

if(RGF_ENABLE_FORMAT_CHECK)
  rgf_find_clang_tool(CLANG_FORMAT_EXE clang-format)
endif()
if(RGF_ENABLE_TIDY_CHECK)
  rgf_find_clang_tool(CLANG_TIDY_EXE clang-tidy)
endif()

file(GLOB_RECURSE ALL_SRCS CONFIGURE_DEPENDS
  "${PROJECT_SOURCE_DIR}/src/*.cpp"
  "${PROJECT_SOURCE_DIR}/src/*.hpp"
  "${PROJECT_SOURCE_DIR}/dll/*.cpp"
  "${PROJECT_SOURCE_DIR}/dll/*.hpp"
  "${PROJECT_SOURCE_DIR}/include/*.hpp"
)

set(SCRIPTS_DIR "${PROJECT_SOURCE_DIR}/tests/scripts")
set(FORMAT_CONFIG "${PROJECT_SOURCE_DIR}/.clang-format")
set(TIDY_CONFIG "${PROJECT_SOURCE_DIR}/.clang-tidy")

if(RGF_ENABLE_FORMAT_CHECK AND CLANG_FORMAT_EXE)
  add_test(
    NAME FormatCheck
    COMMAND ${Python3_EXECUTABLE} ${SCRIPTS_DIR}/check_format.py
    --format-exec ${CLANG_FORMAT_EXE}
    --config ${FORMAT_CONFIG}
    --files ${ALL_SRCS}
  )
endif()

if(RGF_ENABLE_TIDY_CHECK AND CLANG_TIDY_EXE)
  add_test(
    NAME TidyCheck
    COMMAND ${Python3_EXECUTABLE} ${SCRIPTS_DIR}/check_tidy.py
    --tidy-exec ${CLANG_TIDY_EXE}
    --build-dir ${CMAKE_BINARY_DIR}
    --config ${TIDY_CONFIG}
    ${ALL_SRCS}
  )
endif()
