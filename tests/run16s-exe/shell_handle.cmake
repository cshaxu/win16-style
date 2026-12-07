include("${CMAKE_CURRENT_LIST_DIR}/stage_win16_fixture.cmake")
if(NOT DEFINED MODE)
  set(MODE "--handle-control")
endif()
if(NOT MODE MATCHES "^--(handle-control|invalid|invalid-handle)$")
  message(FATAL_ERROR "Unsupported fixture mode: ${MODE}")
endif()

file(COPY "${FIXTURE}" DESTINATION "${package}")
get_filename_component(name "${FIXTURE}" NAME)
set(target "${package}/${name}")
execute_process(COMMAND "${target}" "${MODE}" TIMEOUT 15
                RESULT_VARIABLE native OUTPUT_VARIABLE native_output ERROR_VARIABLE native_error)
execute_process(COMMAND "${launcher}" Win16 "${target}" "${MODE}" TIMEOUT 15
                RESULT_VARIABLE styled OUTPUT_VARIABLE styled_output ERROR_VARIABLE styled_error)
message("native=${native} ${native_output}; styled=${styled} ${styled_output}")
if(NOT native STREQUAL "0" OR NOT styled STREQUAL "0" OR NOT native_output STREQUAL styled_output)
  message(FATAL_ERROR "Shell handle behavior differs:\n${native_error}\n${styled_error}")
endif()
