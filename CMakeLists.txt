cmake_minimum_required(VERSION 3.22)
project(NaoArch-DE VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(NAO_DEPS REQUIRED IMPORTED_TARGET
    libdrm
    gbm
    egl
    glesv2
    libinput
    libudev
)

add_executable(naoarch-de
    src/main.cpp
    # Platform
    src/platform/display.cpp
    src/platform/input_handler.cpp
    src/platform/power.cpp
    # //input
    src/platform/input/keyboard_input.cpp
    src/platform/input/pointer_input.cpp
    # Render
    src/render/cursor_renderer.cpp
    src/render/background_renderer.cpp
    # Shell
    src/shell/layout.cpp
    src/shell/top_bar.cpp
    # //bottom_bar
    src/shell/bottom_bar/bottom_bar_config_loader.cpp
    src/shell/bottom_bar/bottom_bar.cpp
)

target_include_directories(naoarch-de PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/includes
    ${CMAKE_CURRENT_SOURCE_DIR}/external
)

target_link_libraries(naoarch-de PRIVATE
    PkgConfig::NAO_DEPS
)

target_compile_options(naoarch-de PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)