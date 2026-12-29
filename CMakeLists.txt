cmake_minimum_required(VERSION 3.20)
project(omarchy_doodle VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(DOODLE_ENABLE_SANITIZERS "Enable ASan + UBSan for debug/test builds" OFF)
option(DOODLE_BUILD_TESTS "Build C++ unit, differential, and stress tests" ON)
option(DOODLE_BUILD_QT_UI "Build native Qt Quick UI (no Chromium) when Qt6 is available" ON)
option(DOODLE_STATIC_LIBSTDCPP "Statically link libstdc++ and libgcc for portable ARM64/desktop binaries" OFF)

find_package(Threads REQUIRED)

add_library(doodle_warnings INTERFACE)
target_compile_options(doodle_warnings INTERFACE
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
    -Wno-missing-field-initializers
)

if(DOODLE_ENABLE_SANITIZERS)
    target_compile_options(doodle_warnings INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(doodle_warnings INTERFACE -fsanitize=address,undefined)
endif()

if(DOODLE_STATIC_LIBSTDCPP)
    add_link_options(-static-libstdc++ -static-libgcc)
endif()

add_library(doodle_core STATIC
    cpp/src/json.cpp
    cpp/src/crypto.cpp
    cpp/src/theme.cpp
    cpp/src/commands.cpp
    cpp/src/sketch.cpp
    cpp/src/board.cpp
    cpp/src/http_ws.cpp
    cpp/src/ws_client.cpp
    cpp/src/assistant.cpp
)
target_include_directories(doodle_core PUBLIC cpp/src)
target_link_libraries(doodle_core PUBLIC Threads::Threads doodle_warnings)

add_executable(doodle-host cpp/src/main_host.cpp)
target_link_libraries(doodle-host PRIVATE doodle_core)

add_executable(doodle-draw cpp/src/main_draw.cpp)
target_link_libraries(doodle-draw PRIVATE doodle_core)

if(DOODLE_BUILD_TESTS)
    enable_testing()
    add_executable(doodle-tests cpp/tests/unit_tests.cpp)
    target_link_libraries(doodle-tests PRIVATE doodle_core)
    add_test(NAME doodle_unit_tests COMMAND doodle-tests)

    add_executable(doodle-diff-cli cpp/tests/diff_cli.cpp)
    target_link_libraries(doodle-diff-cli PRIVATE doodle_core)
endif()

install(TARGETS doodle-host doodle-draw RUNTIME DESTINATION bin)

if(DOODLE_BUILD_QT_UI)
    find_package(Qt6 QUIET COMPONENTS Core Gui Qml Quick QuickControls2 Svg)
    if(Qt6_FOUND)
        set(CMAKE_AUTOMOC ON)
        set(CMAKE_AUTORCC ON)
        add_executable(doodle-ui
            cpp/ui/main_ui.cpp
            cpp/ui/theme_qt.cpp
            cpp/ui/doodle_bridge.cpp
            cpp/ui/board_canvas.cpp
            cpp/ui/resources.qrc
        )
        target_link_libraries(doodle-ui PRIVATE
            doodle_core
            Qt6::Core
            Qt6::Gui
            Qt6::Qml
            Qt6::Quick
            Qt6::QuickControls2
            Qt6::Svg
        )
        install(TARGETS doodle-ui RUNTIME DESTINATION bin)
    else()
        message(STATUS "Qt6Quick not found; skipping native doodle-ui target")
    endif()
endif()
