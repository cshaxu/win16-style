execute_process(
  COMMAND "${PAINTER}" --leak-negative
  RESULT_VARIABLE result
  OUTPUT_VARIABLE stdout
  ERROR_VARIABLE stderr
  TIMEOUT 30)
set(output "${stdout}${stderr}")
if(NOT result STREQUAL "1" OR
   NOT output MATCHES "INJECTED PAINTER LEAK live=[1-9][0-9]*" OR
   NOT output MATCHES "CONTROL PRESENT FAIL line=")
  message(FATAL_ERROR "Expected the painter to reject a deliberate leak (exit ${result}):\n${output}")
endif()
message("PAINTER NEGATIVE PASS deliberate owned bitmap leak rejected by the actual instrumented painter")
