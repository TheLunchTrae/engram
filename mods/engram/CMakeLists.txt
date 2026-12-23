add_subdirectory(core)

if(ENGRAM_BUILD_MODS)
    file(GLOB_RECURSE ENGRAM_MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp)
    add_library(Engram SHARED ${ENGRAM_MOD_SOURCES})
    target_link_libraries(Engram engram_core)
    setup_geode_mod(Engram)
endif()
