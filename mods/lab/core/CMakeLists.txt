# Lab core: the recording of a run, the plan of a replay, the sweep that
# finds which shifts still pass, the session that orders it all, the
# comparison of click patterns, the beat the player's clicks keep, and the
# short English texts. It uses the C++ standard library and Engram's core
# types only, so it builds and tests natively on any host.
add_library(lab_core STATIC
    src/compare.cpp
    src/recording.cpp
    src/rhythm.cpp
    src/session.cpp
    src/sweep.cpp
    src/text.cpp
)
target_include_directories(lab_core PUBLIC include)
target_link_libraries(lab_core PUBLIC engram_core)
# The core promises C++20, so it is built as C++20 even where the mod around
# it uses a later standard.
set_target_properties(lab_core PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(lab_core PRIVATE /W4)
else()
    target_compile_options(lab_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(ENGRAM_BUILD_TESTS)
    add_executable(lab_core_tests
        tests/compare_test.cpp
        tests/insteps_test.cpp
        tests/main.cpp
        tests/recording_test.cpp
        tests/rhythm_test.cpp
        tests/session_test.cpp
        tests/sweep_test.cpp
        tests/text_test.cpp
    )
    target_link_libraries(lab_core_tests PRIVATE lab_core doctest::doctest)
    set_target_properties(lab_core_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    add_test(NAME lab_core_tests COMMAND lab_core_tests)
endif()
