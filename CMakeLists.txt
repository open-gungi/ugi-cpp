cmake_minimum_required(VERSION 3.24)
project(ugi-client VERSION 0.1.0 LANGUAGES CXX
        DESCRIPTION "A client library for the Universal Gungi Interface"
        HOMEPAGE_URL "https://github.com/open-gungi/ugi-cpp")

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "How to build, if nobody says" FORCE)
endif()

option(UGI_CLIENT_BUILD_TESTS "Build the tests and examples of ugi-client" ${PROJECT_IS_TOP_LEVEL})
option(UGI_CLIENT_INSTALL "Install ugi-client" ${PROJECT_IS_TOP_LEVEL})
option(UGI_CLIENT_FETCH_DEPENDENCIES "Download the dependencies that are not found" OFF)

include(cmake/dependencies.cmake)
find_package(Threads REQUIRED)

add_library(ugi-client
  src/client.cpp
  src/connection.cpp
  src/messages.cpp
  src/notation.cpp
  src/request.cpp
  $<IF:$<PLATFORM_ID:Windows>,src/process_windows.cpp,src/process_posix.cpp>)
add_library(ugi::client ALIAS ugi-client)

target_sources(ugi-client PUBLIC FILE_SET HEADERS
  BASE_DIRS include generated/public
  FILES include/ugi/client.hpp include/ugi/notation.hpp generated/public/ugi/types.hpp)
target_include_directories(ugi-client PRIVATE src generated/private)
target_compile_features(ugi-client PUBLIC cxx_std_20)
# The JSON library is a matter of the source files alone: who uses this library does not need it.
target_link_libraries(ugi-client
  PUBLIC Threads::Threads
  PRIVATE $<BUILD_INTERFACE:nlohmann_json::nlohmann_json>)
set_target_properties(ugi-client PROPERTIES
  EXPORT_NAME client
  CXX_EXTENSIONS OFF
  POSITION_INDEPENDENT_CODE ON
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
  # What the public headers do not declare stays inside, and the JSON library with it.
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  WINDOWS_EXPORT_ALL_SYMBOLS ON)

# Warnings are for those who work on this library. The preset `dev` makes them errors.
if(PROJECT_IS_TOP_LEVEL AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_library(ugi-client-warnings INTERFACE)
  target_compile_options(ugi-client-warnings INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wnon-virtual-dtor
    -Wold-style-cast -Woverloaded-virtual)
  target_link_libraries(ugi-client PRIVATE $<BUILD_INTERFACE:ugi-client-warnings>)
endif()

if(UGI_CLIENT_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  set(package_dir ${CMAKE_INSTALL_LIBDIR}/cmake/ugi-client)
  install(TARGETS ugi-client EXPORT ugi-client-targets FILE_SET HEADERS)
  install(EXPORT ugi-client-targets NAMESPACE ugi:: DESTINATION ${package_dir})
  configure_package_config_file(cmake/ugi-client-config.cmake.in ugi-client-config.cmake
    INSTALL_DESTINATION ${package_dir})
  # Before 1.0, a change of the second number may break things.
  write_basic_package_version_file(ugi-client-config-version.cmake
    COMPATIBILITY SameMinorVersion)
  install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/ugi-client-config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/ugi-client-config-version.cmake
    DESTINATION ${package_dir})
  # The JSON library is compiled in, so its licence goes along.
  install(FILES LICENSE licenses/nlohmann_json.txt
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/ugi-client)
endif()

if(UGI_CLIENT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(examples)
  add_subdirectory(tests)
endif()
