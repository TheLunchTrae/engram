# Engram core: anchor clustering, statistics, mastery, scheduling, importers
# and export. It uses the C++ standard library and nlohmann/json only, so it
# builds and tests natively on any host.
include(FetchContent)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(nlohmann_json)

add_library(engram_core STATIC
    src/analysis.cpp
    src/anchors.cpp
    src/export.cpp
    src/file.cpp
    src/import_death_tracker.cpp
    src/import_native.cpp
    src/log.cpp
    src/prefs.cpp
    src/recorder.cpp
    src/scheduler.cpp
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
    FetchContent_Declare(
        doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.12.tar.gz
        URL_HASH SHA256=73381c7aa4dee704bd935609668cf41880ea7f19fa0504a200e13b74999c2d70
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(doctest)

    add_executable(engram_core_tests
        tests/main.cpp
        tests/analysis_test.cpp
        tests/anchors_test.cpp
        tests/export_test.cpp
        tests/file_test.cpp
        tests/import_death_tracker_test.cpp
        tests/import_native_test.cpp
        tests/log_test.cpp
        tests/prefs_test.cpp
        tests/recorder_test.cpp
        tests/scheduler_test.cpp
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
