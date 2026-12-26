# nlohmann_json, and doctest for the tests: found, or fetched if the user asks for it.

if(UGI_CLIENT_FETCH_DEPENDENCIES)
  include(FetchContent)
  FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    FIND_PACKAGE_ARGS 3.11)
  FetchContent_MakeAvailable(nlohmann_json)
else()
  find_package(nlohmann_json 3.11 REQUIRED)
endif()

if(UGI_CLIENT_BUILD_TESTS)
  if(UGI_CLIENT_FETCH_DEPENDENCIES)
    FetchContent_Declare(doctest
      URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.2.tar.gz
      URL_HASH SHA256=9189960c2bbbc4f3382ce0773b2bb5f13e3afd8fed47f55f193e11e85a4f9854
      FIND_PACKAGE_ARGS)
    set(DOCTEST_NO_INSTALL ON)
    FetchContent_MakeAvailable(doctest)
  else()
    find_package(doctest REQUIRED)
  endif()
endif()
