add_executable(ugi-test-engine engine.cpp)
target_compile_features(ugi-test-engine PRIVATE cxx_std_20)
if(MSVC)  # It would rather have functions of its own than std::getenv.
  target_compile_definitions(ugi-test-engine PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_link_libraries(ugi-test-engine PRIVATE
  nlohmann_json::nlohmann_json $<TARGET_NAME_IF_EXISTS:ugi-client-warnings>)

add_executable(ugi-test-leaver leaver.cpp)
target_link_libraries(ugi-test-leaver PRIVATE
  ugi::client $<TARGET_NAME_IF_EXISTS:ugi-client-warnings>)

add_executable(ugi-tests
  fake_engine.cpp
  main.cpp
  process_test.cpp
  scenarios_test.cpp
  session_test.cpp
  support.cpp
  vectors_test.cpp)
target_include_directories(ugi-tests PRIVATE ../generated/private)
target_compile_definitions(ugi-tests PRIVATE
  UGI_SPEC_DIR="${PROJECT_SOURCE_DIR}/spec"
  UGI_TEST_ENGINE="$<TARGET_FILE:ugi-test-engine>"
  UGI_TEST_LEAVER="$<TARGET_FILE:ugi-test-leaver>")
add_dependencies(ugi-tests ugi-test-engine ugi-test-leaver)
target_link_libraries(ugi-tests PRIVATE
  ugi::client doctest::doctest nlohmann_json::nlohmann_json
  $<TARGET_NAME_IF_EXISTS:ugi-client-warnings>)

add_test(NAME library COMMAND ugi-tests)
set_tests_properties(library PROPERTIES TIMEOUT 300)
add_test(NAME example COMMAND best_move $<TARGET_FILE:ugi-test-engine>)
set_tests_properties(example PROPERTIES PASS_REGULAR_EXPRESSION "best move: P\\*e3")
add_test(NAME example-in-readme
  COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_LIST_DIR}/readme.cmake)
add_test(NAME spec-unchanged
  COMMAND ${CMAKE_COMMAND} -DSPEC_DIR=${PROJECT_SOURCE_DIR}/spec -P ${CMAKE_CURRENT_LIST_DIR}/spec.cmake)

if(UGI_CLIENT_INSTALL AND NOT CMAKE_CROSSCOMPILING)
  foreach(mode package subdirectory)
    add_test(NAME consumer-${mode} COMMAND ${CMAKE_COMMAND}
      -DMODE=${mode} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -DBUILD_DIR=${PROJECT_BINARY_DIR}
      -DCONFIG=$<CONFIG> -DGENERATOR=${CMAKE_GENERATOR} -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
      -DCXX_FLAGS=${CMAKE_CXX_FLAGS}
      -DJSON_DIR=${nlohmann_json_DIR} -DJSON_SOURCE_DIR=${nlohmann_json_SOURCE_DIR}
      -DENGINE=$<TARGET_FILE:ugi-test-engine>
      -P ${CMAKE_CURRENT_LIST_DIR}/consumer.cmake)
  endforeach()
endif()

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_CROSSCOMPILING)
  add_test(NAME build-type COMMAND ${CMAKE_COMMAND}
    -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/build-type
    -DGENERATOR=${CMAKE_GENERATOR} -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
    -DJSON_DIR=${nlohmann_json_DIR} -DJSON_SOURCE_DIR=${nlohmann_json_SOURCE_DIR}
    -P ${CMAKE_CURRENT_LIST_DIR}/build_type.cmake)
endif()

if(BUILD_SHARED_LIBS AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(NAME exports COMMAND ${CMAKE_COMMAND}
    -DNM=${CMAKE_NM} -DLIBRARY=$<TARGET_FILE:ugi-client>
    -P ${CMAKE_CURRENT_LIST_DIR}/exports.cmake)
endif()

find_program(QUICKTYPE quicktype)
find_program(JQ jq)
find_program(CLANG_FORMAT clang-format)
if(QUICKTYPE AND JQ AND CLANG_FORMAT)
  add_test(NAME generated-types
    COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
      -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated -P ${CMAKE_CURRENT_LIST_DIR}/generated.cmake)
endif()
