# The workspace: every mod in mods/ is one target with its own mod.json, and
# one configure builds them all.
#
# 3.28 is the first version whose FetchContent takes EXCLUDE_FROM_ALL.
cmake_minimum_required(VERSION 3.28)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(EngramWorkspace LANGUAGES CXX)

# The mods need the Geode SDK and a Windows toolchain. The cores and their
# tests need neither, so a plain native configure builds just those.
if(DEFINED ENV{GEODE_SDK} AND WIN32)
    set(ENGRAM_MODS_DEFAULT ON)
else()
    set(ENGRAM_MODS_DEFAULT OFF)
endif()
option(ENGRAM_BUILD_MODS "Build the Geode mods" ${ENGRAM_MODS_DEFAULT})
if(ENGRAM_BUILD_MODS)
    set(ENGRAM_TESTS_DEFAULT OFF)
else()
    set(ENGRAM_TESTS_DEFAULT ON)
endif()
option(ENGRAM_BUILD_TESTS "Build the core tests" ${ENGRAM_TESTS_DEFAULT})

# The libraries the cores share are pinned here, once.
include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(nlohmann_json)

if(ENGRAM_BUILD_TESTS)
    enable_testing()
    FetchContent_Declare(
        doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.12.tar.gz
        URL_HASH SHA256=73381c7aa4dee704bd935609668cf41880ea7f19fa0504a200e13b74999c2d70
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(doctest)
endif()

if(ENGRAM_BUILD_MODS)
    if(NOT DEFINED ENV{GEODE_SDK})
        message(FATAL_ERROR "Set GEODE_SDK to the Geode SDK to build the mods")
    endif()
    add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
endif()

# A mod comes after the mods it depends on. Geode's build looks a dependency
# up among the mods this build has already set up, and the lab also uses
# Engram's core and interface header.
add_subdirectory(mods/installer)
add_subdirectory(mods/engram)
add_subdirectory(mods/lab)
