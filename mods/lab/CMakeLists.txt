add_subdirectory(core)

if(ENGRAM_BUILD_MODS)
    file(GLOB_RECURSE LAB_MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp)
    add_library(EngramLab SHARED ${LAB_MOD_SOURCES})
    # engram_api is Engram's interface header. Nothing of Engram's mod is
    # linked: the calls travel as Geode events.
    target_link_libraries(EngramLab lab_core engram_api)
    setup_geode_mod(EngramLab)
endif()
