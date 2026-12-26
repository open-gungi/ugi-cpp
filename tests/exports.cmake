# A shared library shows what is its own, and nothing of the JSON library inside it.
cmake_minimum_required(VERSION 3.24)

execute_process(COMMAND ${NM} -D -C --defined-only ${LIBRARY}
  OUTPUT_VARIABLE names COMMAND_ERROR_IS_FATAL ANY)
if(NOT names MATCHES "ugi::start\\(")
  message(FATAL_ERROR "ugi::start is missing:\n${names}")
endif()
if(names MATCHES "[^\n]*nlohmann[^\n]*")
  message(FATAL_ERROR "this should not be visible: ${CMAKE_MATCH_0}")
endif()
