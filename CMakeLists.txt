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
    freetype2
    libpng16
    x11
)

add_executable(naoarch-de
    src/main.cpp
    # App
    src/app/app_controller_apps.cpp
    src/app/app_controller_brightness.cpp
    src/app/app_controller_display.cpp
    src/app/app_controller_input_drm.cpp
    src/app/app_controller_input_x11.cpp
    src/app/app_controller_settings.cpp
    src/app/app_controller_sound.cpp
    src/app/app_controller_tray.cpp
    src/app/app_controller.cpp
    src/app/process_audio_env.cpp
    src/app/process_lifecycle.cpp
    src/app/shell_config.cpp
    # Compositor
    src/compositor/hover.cpp
    src/compositor/window_actions.cpp
    src/compositor/window_control_bar.cpp
    src/compositor/window_controller.cpp
    src/compositor/window_priority.cpp
    src/compositor/window.cpp
    # // Views
    src/compositor/views/settings_window_draw.cpp
    src/compositor/views/settings_window_shader.cpp
    src/compositor/views/settings_window.cpp
    # // // Settings
    src/compositor/views/settings/bottom_bar/apps_page.cpp
    src/compositor/views/settings/bottom_bar/bottom_bar_page.cpp
    src/compositor/views/settings/display_page.cpp
    src/compositor/views/settings/general_page.cpp
    src/compositor/views/settings/input_page.cpp
    src/compositor/views/settings/settings_common.cpp
    src/compositor/views/settings/top_bar_page.cpp
    # Config
    src/config/config_parse.cpp
    # // Widgets
    src/compositor/widgets/brightness_widget.cpp
    src/compositor/widgets/checkbox.cpp
    src/compositor/widgets/dropdown.cpp
    src/compositor/widgets/input_box.cpp
    src/compositor/widgets/settings.cpp
    src/compositor/widgets/slider.cpp
    src/compositor/widgets/sound_widget.cpp
    src/compositor/widgets/taskbar_context_menu.cpp
    src/compositor/widgets/icon_picker.cpp
    # Platform
    src/platform/brightness_backend.cpp
    src/platform/display.cpp
    src/platform/gbm_egl_context.cpp
    src/platform/input_handler.cpp
    src/platform/power.cpp
    src/platform/x11_display.cpp
    src/platform/x11_event_poller.cpp
    src/platform/x11_external_window.cpp
    src/platform/x11_session.cpp
    src/platform/x11_window_stacking.cpp
    # //input
    src/platform/input/keyboard_input.cpp
    src/platform/input/pointer_input.cpp
    # Render
    src/render/cursor_renderer.cpp
    src/render/background_renderer.cpp
    src/render/font_atlas.cpp
    src/render/gl_program.cpp
    # // geometry
    src/render/geometry/cursor_mesh.cpp
    # Shell
    src/shell/external_app_watcher.cpp
    src/shell/layout.cpp
    src/shell/shortcuts_config.cpp
    src/shell/top_bar.cpp
    # //bottom_bar
    src/shell/bottom_bar/bottom_bar_config_loader.cpp
    src/shell/bottom_bar/bottom_bar_painter.cpp
    src/shell/bottom_bar/bottom_bar_spatial.cpp
    src/shell/bottom_bar/bottom_bar.cpp
    src/shell/bottom_bar/icon_scanner.cpp
    # //top_bar
    src/shell/top_bar/brightness_controller.cpp
    src/shell/top_bar/sound_controller.cpp
)

target_compile_definitions(naoarch-de PRIVATE
    NAO_DEFAULT_FONT_PATH="/usr/share/fonts/TTF/DejaVuSans.ttf"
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