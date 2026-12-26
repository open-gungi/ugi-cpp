# Who names no build type gets an optimised library.
cmake_minimum_required(VERSION 3.24)

file(REMOVE_RECURSE ${WORK_DIR})
set(json -Dnlohmann_json_DIR=${JSON_DIR})
if(JSON_SOURCE_DIR)
  set(json -DUGI_CLIENT_FETCH_DEPENDENCIES=ON
    -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=${JSON_SOURCE_DIR})
endif()
execute_process(COMMAND ${CMAKE_COMMAND} -S ${SOURCE_DIR} -B ${WORK_DIR} -G ${GENERATOR}
  -DCMAKE_CXX_COMPILER=${CXX_COMPILER} -DUGI_CLIENT_BUILD_TESTS=OFF ${json}
  COMMAND_ERROR_IS_FATAL ANY)
load_cache(${WORK_DIR} READ_WITH_PREFIX found_ CMAKE_BUILD_TYPE)
if(NOT found_CMAKE_BUILD_TYPE STREQUAL "Release")
  message(FATAL_ERROR "the build type is \"${found_CMAKE_BUILD_TYPE}\"")
endif()
