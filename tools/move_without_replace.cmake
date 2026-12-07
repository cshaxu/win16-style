cmake_minimum_required(VERSION 3.25)

file(RENAME "${SOURCE}" "${DESTINATION}" RESULT move_result NO_REPLACE)
if(NOT move_result STREQUAL "0")
    message(FATAL_ERROR "Cannot move ${SOURCE} to ${DESTINATION}: ${move_result}")
endif()
