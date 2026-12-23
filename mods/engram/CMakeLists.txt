add_subdirectory(core)

# The header other mods include to call Engram, with the core types it passes.
add_library(engram_api INTERFACE)
target_include_directories(engram_api INTERFACE api)
target_link_libraries(engram_api INTERFACE engram_core)

if(ENGRAM_BUILD_MODS)
    file(GLOB_RECURSE ENGRAM_MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp)
    add_library(Engram SHARED ${ENGRAM_MOD_SOURCES})
    target_link_libraries(Engram engram_core engram_api)
    setup_geode_mod(Engram)
endif()
