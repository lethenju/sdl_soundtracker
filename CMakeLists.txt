##
## @file CMakeLists.txt
## @brief Build configuration for the ProTracker-style sound tracker.
##
## Targets:
##   - engine   (static library): SDL2 foundation (renderer, audio, input, font)
##   - tracker  (executable):     The tracker application
##   - tracker_tests (executable): CppUnit test suite
##   - lint     (custom target):  cpplint static analysis
##   - check    (custom target):  cppcheck static analysis
##

cmake_minimum_required(VERSION 3.20)
project(Tracker LANGUAGES CXX)

# Enable Objective-C++ on Apple platforms for the native file dialog.
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL2 REQUIRED)

# --- Engine static library ---
# Core systems: SDL2 window management, 2D rendering with bitmap font,
# keyboard input, the real-time tracker audio engine, and the MOD player.
add_library(engine STATIC
    engine/Engine.cpp
    engine/Input.cpp
    engine/Renderer.cpp
    engine/TrackerAudio.cpp
    engine/ModPlayer.cpp
    $<$<BOOL:${APPLE}>:engine/FileDialog.mm>
)
target_include_directories(engine PUBLIC ${CMAKE_SOURCE_DIR} ${SDL2_INCLUDE_DIRS})
target_link_libraries(engine PUBLIC ${SDL2_LIBRARIES})

# Link the native macOS AppKit framework for the NSOpenPanel file dialog.
if(APPLE)
    target_link_libraries(engine PUBLIC "-framework AppKit")
endif()
target_compile_features(engine PUBLIC cxx_std_20)

# --- Tracker executable ---
add_executable(tracker
    tracker/main.cpp
    tracker/TrackerApp.cpp
    tracker/PatternEditor.cpp
    tracker/InstrumentEditor.cpp
    tracker/SongEditor.cpp
    tracker/mod/ModBinaryReader.cpp
    tracker/mod/ModFormatInfo.cpp
    tracker/mod/ModParser.cpp
)
target_include_directories(tracker PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(tracker PRIVATE engine)

# --- Tests (CppUnit) ---
# CppUnit must be installed (e.g. brew install cppunit on macOS).
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(CPPUNIT cppunit)
endif()

if(CPPUNIT_FOUND)
    add_executable(tracker_tests
        tests/test_main.cpp
        tests/test_types.cpp
        tests/test_bitmap_font.cpp
        tests/test_audio.cpp
        tests/test_sequencer.cpp
    )
    target_include_directories(tracker_tests PRIVATE
        ${CMAKE_SOURCE_DIR} ${CPPUNIT_INCLUDE_DIRS})
    target_link_directories(tracker_tests PRIVATE ${CPPUNIT_LIBRARY_DIRS})
    target_link_libraries(tracker_tests PRIVATE
        engine ${CPPUNIT_LIBRARIES})
    enable_testing()
    add_test(NAME TrackerTests COMMAND tracker_tests)
else()
    message(STATUS "CppUnit not found — test target disabled. Install with: brew install cppunit")
endif()

# --- Static analysis: cpplint ---
find_program(CPPLINT cpplint)
if(CPPLINT)
    add_custom_target(lint
        COMMAND ${CPPLINT}
            --recursive
            --filter=-legal/copyright,-build/include_subdir
            ${CMAKE_SOURCE_DIR}/engine/
            ${CMAKE_SOURCE_DIR}/tracker/
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Running cpplint static analysis..."
    )
else()
    message(STATUS "cpplint not found — lint target disabled. Install with: pip install cpplint")
endif()

# --- Static analysis: cppcheck ---
find_program(CPPCHECK cppcheck)
if(CPPCHECK)
    add_custom_target(check
        COMMAND ${CPPCHECK}
            --enable=all
            --std=c++20
            --suppress=missingIncludeSystem
            --suppress=unmatchedSuppression
            -I${CMAKE_SOURCE_DIR}
            ${CMAKE_SOURCE_DIR}/engine/
            ${CMAKE_SOURCE_DIR}/tracker/
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Running cppcheck static analysis..."
    )
else()
    message(STATUS "cppcheck not found — check target disabled. Install with: brew install cppcheck")
endif()
