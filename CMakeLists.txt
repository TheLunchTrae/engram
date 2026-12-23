# 3.28 is the first version whose FetchContent takes EXCLUDE_FROM_ALL.
cmake_minimum_required(VERSION 3.28)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(Engram VERSION 0.1.0 LANGUAGES CXX)

# The mod needs the Geode SDK and a Windows toolchain. The core and its tests
# need neither, so a plain native configure builds just those.
if(DEFINED ENV{GEODE_SDK} AND WIN32)
    set(ENGRAM_MOD_DEFAULT ON)
else()
    set(ENGRAM_MOD_DEFAULT OFF)
endif()
option(ENGRAM_BUILD_MOD "Build the Geode mod" ${ENGRAM_MOD_DEFAULT})
if(ENGRAM_BUILD_MOD)
    set(ENGRAM_TESTS_DEFAULT OFF)
else()
    set(ENGRAM_TESTS_DEFAULT ON)
endif()
option(ENGRAM_BUILD_TESTS "Build the core tests" ${ENGRAM_TESTS_DEFAULT})

if(ENGRAM_BUILD_TESTS)
    enable_testing()
endif()
add_subdirectory(core)

if(ENGRAM_BUILD_MOD)
    file(GLOB_RECURSE ENGRAM_MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp)
    add_library(${PROJECT_NAME} SHARED ${ENGRAM_MOD_SOURCES})
    target_link_libraries(${PROJECT_NAME} engram_core)

    if(NOT DEFINED ENV{GEODE_SDK})
        message(FATAL_ERROR "Set GEODE_SDK to the Geode SDK to build the mod")
    endif()
    add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
    setup_geode_mod(${PROJECT_NAME})
endif()
