# Makes generated/ again and compares.
cmake_minimum_required(VERSION 3.24)

file(REMOVE_RECURSE ${WORK_DIR})
execute_process(COMMAND bash ${SOURCE_DIR}/tools/generate.sh ${WORK_DIR}
  COMMAND_ERROR_IS_FATAL ANY)
foreach(file public/ugi/types.hpp private/types_json.hpp)
  execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files
    ${WORK_DIR}/${file} ${SOURCE_DIR}/generated/${file} COMMAND_ERROR_IS_FATAL ANY)
endforeach()
