# A program that uses the library, in the way that UGI_CLIENT_SOURCE_DIR says: as a part of its own
# build if it is set, and as an installed package if it is not.
cmake_minimum_required(VERSION 3.24)
project(consumer LANGUAGES CXX)

if(UGI_CLIENT_SOURCE_DIR)
  include(FetchContent)
  FetchContent_Declare(ugi-client SOURCE_DIR ${UGI_CLIENT_SOURCE_DIR})
  FetchContent_MakeAvailable(ugi-client)
else()
  find_package(ugi-client 0.1 REQUIRED)
endif()

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE ugi::client)
