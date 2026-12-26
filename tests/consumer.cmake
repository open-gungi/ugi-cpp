# Builds and runs tests/consumer. MODE is `package` or `subdirectory`.
cmake_minimum_required(VERSION 3.24)

function(run)
  execute_process(COMMAND ${ARGV} COMMAND_ERROR_IS_FATAL ANY)
endfunction()

set(work ${BUILD_DIR}/consumer-${MODE})
file(REMOVE_RECURSE ${work})
set(arguments -G ${GENERATOR} -DCMAKE_CXX_COMPILER=${CXX_COMPILER} -DCMAKE_CXX_FLAGS=${CXX_FLAGS}
  -DCMAKE_BUILD_TYPE=${CONFIG})
if(MODE STREQUAL "package")
  run(${CMAKE_COMMAND} --install ${BUILD_DIR} --config ${CONFIG} --prefix ${work}/installed)
  list(APPEND arguments -DCMAKE_PREFIX_PATH=${work}/installed)
else()
  list(APPEND arguments -DUGI_CLIENT_SOURCE_DIR=${SOURCE_DIR}
    -Dnlohmann_json_DIR=${JSON_DIR})
endif()
run(${CMAKE_COMMAND} -S ${SOURCE_DIR}/tests/consumer -B ${work}/build ${arguments})
run(${CMAKE_COMMAND} --build ${work}/build --config ${CONFIG})
find_program(consumer consumer REQUIRED NO_DEFAULT_PATH
  PATHS ${work}/build ${work}/build/${CONFIG})
run(${consumer} ${ENGINE})
