cmake_minimum_required(VERSION 3.16)
project(aoc_cli LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LIBCURL QUIET IMPORTED_TARGET libcurl)
endif()

if(TARGET PkgConfig::LIBCURL)
    set(AOC_CURL_TARGET PkgConfig::LIBCURL)
else()
    find_package(CURL REQUIRED)
    set(AOC_CURL_TARGET CURL::libcurl)
endif()

add_executable(aoc src/main.cpp)
target_link_libraries(aoc PRIVATE ${AOC_CURL_TARGET})
