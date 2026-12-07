cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_LIST_DIR}/stage_win16_fixture.cmake")
file(COPY "${FIXTURE}" DESTINATION "${package}")
get_filename_component(name "${FIXTURE}" NAME)
set(target "${package}/${name}")
execute_process(COMMAND "${target}" TIMEOUT 15
                RESULT_VARIABLE native OUTPUT_VARIABLE native_output ERROR_VARIABLE native_error)
execute_process(COMMAND "${launcher}" Win16 "${target}" styled TIMEOUT 15
                RESULT_VARIABLE styled OUTPUT_VARIABLE styled_output ERROR_VARIABLE styled_error)
message("native=${native} ${native_output}; styled=${styled} ${styled_output}")

if(native STREQUAL "77" AND styled STREQUAL "77")
  message("WINDOW BAND BOTH SKIP")
  return()
endif()
set(invalid "BAND INVALID window=0 error=1407")
if(NOT native STREQUAL "0" OR NOT styled STREQUAL "0" OR
   NOT native_output MATCHES "attached=0 expected=0" OR NOT styled_output MATCHES "attached=1 expected=1" OR
   NOT styled_output MATCHES "BAND REMOVE removed=1 remaining=0" OR
   NOT native_output MATCHES "${invalid}" OR NOT styled_output MATCHES "${invalid}")
  message(FATAL_ERROR "Window band comparison failed:\n${native_error}\n${styled_error}")
endif()
