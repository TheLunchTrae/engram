# Installer core: versions, the mods the installer looks after, reading the
# list of releases, deciding what to offer and download, and the short English
# texts. It uses the C++
# standard library and nlohmann/json only, so it builds and tests natively on
# any host.
add_library(installer_core STATIC
    src/catalog.cpp
    src/releases.cpp
    src/session.cpp
    src/text.cpp
    src/version.cpp
)
target_include_directories(installer_core PUBLIC include)
target_link_libraries(installer_core PRIVATE nlohmann_json::nlohmann_json)
# The core promises C++20, so it is built as C++20 even where the mod around
# it uses a later standard.
set_target_properties(installer_core PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(installer_core PRIVATE /W4)
else()
    target_compile_options(installer_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(ENGRAM_BUILD_TESTS)
    add_executable(installer_core_tests
        tests/main.cpp
        tests/catalog_test.cpp
        tests/releases_test.cpp
        tests/session_test.cpp
        tests/text_test.cpp
        tests/version_test.cpp
    )
    target_link_libraries(installer_core_tests PRIVATE installer_core nlohmann_json::nlohmann_json doctest::doctest)
    # The catalog test reads each mod's mod.json.
    target_compile_definitions(installer_core_tests PRIVATE INSTALLER_MODS_DIR="${PROJECT_SOURCE_DIR}/mods")
    set_target_properties(installer_core_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    add_test(NAME installer_core_tests COMMAND installer_core_tests)
endif()
