# Compares spec/ with the checksums that came with it.
cmake_minimum_required(VERSION 3.24)

file(STRINGS ${SPEC_DIR}/SHA256SUMS lines)
foreach(line IN LISTS lines)
  string(REGEX MATCH "^([0-9a-f]+)  \\./(.+)$" matched ${line})
  file(SHA256 ${SPEC_DIR}/${CMAKE_MATCH_2} hash)
  if(NOT hash STREQUAL CMAKE_MATCH_1)
    message(SEND_ERROR "spec/${CMAKE_MATCH_2} has been changed")
  endif()
  list(APPEND listed ${CMAKE_MATCH_2})
endforeach()

file(GLOB_RECURSE files RELATIVE ${SPEC_DIR} ${SPEC_DIR}/*)
list(REMOVE_ITEM files SHA256SUMS ${listed})
if(files OR NOT listed)
  message(SEND_ERROR "not in SHA256SUMS: ${files}")
endif()
