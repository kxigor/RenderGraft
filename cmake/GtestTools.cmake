include_guard()

function(add_gtest TEST_NAME)
  cmake_parse_arguments(
    TEST_ARGS
    "EXCLUSIVE"
    "WORKING_DIRECTORY"
    "SOURCES;LIBRARIES;INCLUDE_DIRECTORIES;COMPILE_OPTIONS;COMPILE_DEFINITIONS;LINK_OPTIONS;PROPERTIES"
    ${ARGN}
  )

  if(NOT TEST_ARGS_SOURCES)
    message(FATAL_ERROR "add_gtest requires SOURCES to be specified for test ${TEST_NAME}")
  endif()

  add_executable(${TEST_NAME} ${TEST_ARGS_SOURCES})

  if(TEST_ARGS_COMPILE_OPTIONS)
    target_compile_options(${TEST_NAME} PRIVATE ${TEST_ARGS_COMPILE_OPTIONS})
  endif()

  if(TEST_ARGS_COMPILE_DEFINITIONS)
    target_compile_definitions(${TEST_NAME} PRIVATE ${TEST_ARGS_COMPILE_DEFINITIONS})
  endif()

  if(TEST_ARGS_INCLUDE_DIRECTORIES)
    target_include_directories(${TEST_NAME} PRIVATE ${TEST_ARGS_INCLUDE_DIRECTORIES})
  endif()

  if(TEST_ARGS_LINK_OPTIONS)
    target_link_options(${TEST_NAME} PRIVATE ${TEST_ARGS_LINK_OPTIONS})
  endif()

  target_link_libraries(${TEST_NAME} PRIVATE GTest::gtest_main ${TEST_ARGS_LIBRARIES})
  rgf_apply_project_options(${TEST_NAME})

  add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})

  if(TEST_ARGS_EXCLUSIVE)
    set_tests_properties(${TEST_NAME} PROPERTIES RUN_SERIAL TRUE)
  endif()

  if(TEST_ARGS_WORKING_DIRECTORY)
    set_tests_properties(${TEST_NAME} PROPERTIES WORKING_DIRECTORY ${TEST_ARGS_WORKING_DIRECTORY})
  endif()

  if(TEST_ARGS_PROPERTIES)
    set_tests_properties(${TEST_NAME} PROPERTIES ${TEST_ARGS_PROPERTIES})
  endif()
endfunction()
