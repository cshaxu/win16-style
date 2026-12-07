cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_LIST_DIR}/stage_win16_fixture.cmake")

execute_process(COMMAND "${WAIT_CONTRACT}" "${launcher}" "${TARGET32}" "${TARGET64}" "${TARGET_GUI}"
                RESULT_VARIABLE result TIMEOUT 180)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "Wait contract failed: ${result}")
endif()
