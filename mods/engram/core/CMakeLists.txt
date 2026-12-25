# Engram core: anchor clustering, statistics, mastery, scheduling, importers
# and export. It uses the C++ standard library and nlohmann/json only, so it
# builds and tests natively on any host.
add_library(engram_core STATIC
    src/analysis.cpp
    src/anchors.cpp
    src/clicks.cpp
    src/config.cpp
    src/cues.cpp
    src/export.cpp
    src/file.cpp
    src/import.cpp
    src/import_death_tracker.cpp
    src/import_native.cpp
    src/log.cpp
    src/patterns.cpp
    src/prefs.cpp
    src/recorder.cpp
    src/scheduler.cpp
    src/seeds.cpp
    src/speed.cpp
    src/text.cpp
    src/types.cpp
)
target_include_directories(engram_core PUBLIC include)
target_link_libraries(engram_core PUBLIC nlohmann_json::nlohmann_json)
# The core promises C++20, so it is built as C++20 even where the mod around
# it uses a later standard.
set_target_properties(engram_core PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(engram_core PRIVATE /W4)
else()
    target_compile_options(engram_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(ENGRAM_BUILD_TESTS)
    add_executable(engram_core_tests
        tests/main.cpp
        tests/analysis_test.cpp
        tests/anchors_test.cpp
        tests/clicks_test.cpp
        tests/config_test.cpp
        tests/cues_test.cpp
        tests/export_test.cpp
        tests/file_test.cpp
        tests/import_test.cpp
        tests/import_death_tracker_test.cpp
        tests/import_native_test.cpp
        tests/log_test.cpp
        tests/noclip_test.cpp
        tests/patterns_test.cpp
        tests/prefs_test.cpp
        tests/recorder_test.cpp
        tests/scheduler_test.cpp
        tests/seeds_test.cpp
        tests/speed_test.cpp
        tests/text_test.cpp
    )
    target_link_libraries(engram_core_tests PRIVATE engram_core doctest::doctest)
    set_target_properties(engram_core_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    add_test(NAME engram_core_tests COMMAND engram_core_tests)
endif()
