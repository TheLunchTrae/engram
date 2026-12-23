add_subdirectory(core)

if(ENGRAM_BUILD_MODS)
    file(GLOB_RECURSE INSTALLER_MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp)
    add_library(EngramInstaller SHARED ${INSTALLER_MOD_SOURCES})
    target_link_libraries(EngramInstaller installer_core)
    setup_geode_mod(EngramInstaller)
endif()
