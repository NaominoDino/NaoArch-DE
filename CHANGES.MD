# Changelog

All notable changes to **NaoArch-DE** are documented in this file.

## [0.0.1] - 2026-12-02

### Added
- **Build System & External Dependencies**
  - `CMakeLists.txt`: Configures the `naoarch-de` C++20 target (`CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_EXTENSIONS OFF`) with strict compiler warnings (`-Wall`, `-Wextra`, `-Wpedantic`), resolves `libdrm`, `gbm`, `egl`, `glesv2`, `libinput`, and `libudev` via `PkgConfig`, includes `includes/` and `external/`, and compiles all platform, input, render, and shell sources.
  - `Makefile`: Provides top-level build/workflow automation around the build directory and `naoarch-de` binary.
  - `external/stb_image.h`: Header-only image loader used to decode PNG/raster assets and application icons into RGBA pixel buffers for OpenGL ES 2.0 textures.
  - `assets/backgrounds/wallpaper.png`: Default wallpaper image asset loaded at startup by the background renderer.
  - `config/apps.toml`: Application configuration file defining launchable entries, labels, icons, commands, and custom icon flags.
  - `config/bottom_bar.toml`: TOML configuration file for the bottom bar (`[bar]`, `[style]`, `[colors]`) controlling `enabled`, `height`, `icon_size`, `spacing`, `shape` (`"box"` or `"circle"`), `hover_style` (`"pill"`, `"outline"`, or `"corners"`), arc/ring geometry parameters, and RGBA colors.
  - `config/desktop.toml`: Desktop-level configuration file for shell and environment settings.

- **Core Interfaces, Models & Entry Point**
  - `includes/interface/i_display.hpp`: Abstract display interface defining screen dimensions and frame presentation operations.
  - `includes/interface/i_input_source.hpp`: Abstract interface for input device sources feeding events into the shell input pipeline.
  - `includes/interface/i_layout_engine.hpp`: Abstract layout engine interface for computing shell bar and slot rectangles from display size, metrics, and apps.
  - `includes/interface/i_power_provider.hpp`: Abstract power/status provider interface for battery state and clock formatting.
  - `includes/model/shell_layout.hpp`: Data models for layout geometry (`Rect`), `BarMetricsConfig`, `AppConfigItem`, `AppSlot`, and computed shell layout state (`contains()` hit-testing).
  - `src/main.cpp`: Application entry point initializing signal handlers (`SIGINT`, `SIGTERM`, and `SIGCHLD` ignored), `DrmDisplay`, `SysfsPowerProvider`, `StandardBarLayoutEngine`, `load_bottom_bar_config("config/bottom_bar.toml")`, `BackgroundRenderer`, `TopBar`, `BottomBar`, `CursorRenderer`, and `InputHandler`; runs the `16ms` poll loop, updates `bottom_bar.set_hovered_slot(...)` and `needs_redraw` on `PointerEvent::Kind::Move`, handles `KEY_ESC` exit, spawns apps via `fork()` + `setsid()` + `execl("/bin/sh", ...)`, and renders frames in layer order.

- **Platform, Power & Input Subsystem**
  - `includes/platform/battery_info.hpp`: Data structure (`BatteryInfo`) representing battery availability, capacity percentage, and charging/discharging status.
  - `includes/platform/display.hpp` & `src/platform/display.cpp`: `DrmDisplay` implementation managing DRM/KMS mode-setting, GBM buffers, EGL context setup, GLES2 rendering surface, and `present_frame()` page flipping/swap.
  - `includes/platform/power.hpp` & `src/platform/power.cpp`: `SysfsPowerProvider` implementation reading sysfs battery telemetry (`BAT0`) and formatting the system clock.
  - `includes/platform/input/input_events.hpp`: Event types and enums for pointer motion/buttons (`PointerEvent`) and keyboard keys (`KeyEvent`).
  - `includes/platform/input/pointer_input.hpp` & `src/platform/input/pointer_input.cpp`: `PointerInput` handling `libinput` pointer motion and button events, clamping/tracking pointer coordinates within display bounds, and exposing current pointer position.
  - `includes/platform/input/keyboard_input.hpp` & `src/platform/input/keyboard_input.cpp`: `KeyboardInput` handling `libinput` keyboard press/release events and keycodes.
  - `includes/platform/input_handler.hpp` & `src/platform/input_handler.cpp`: `InputHandler` initializing `libinput` and `libudev` on `"seat0"`, storing `AppSlot` hit targets, dispatching pointer/key/slot-click callbacks, and polling events on each tick.

- **Rendering Subsystem**
  - `includes/render/background_renderer.hpp` & `src/render/background_renderer.cpp`: `BackgroundRenderer` loading the wallpaper image via `stb_image`, uploading an OpenGL ES 2.0 texture, and drawing the full-screen backdrop.
  - `includes/render/cursor_shaders.hpp`: Vertex and fragment shaders for rendering the software cursor in OpenGL ES 2.0.
  - `includes/render/cursor_renderer.hpp` & `src/render/cursor_renderer.cpp`: `CursorRenderer` compiling cursor shaders, managing vertex buffers, and drawing the pointer at `(x, y)` each frame.

- **Shell Layout, Top Bar & Bottom Bar**
  - `includes/shell/layout.hpp` & `src/shell/layout.cpp`: `StandardBarLayoutEngine` computing top bar bounds, bottom bar bounds, and centered/spaced `AppSlot` rectangles.
  - `includes/shell/top_bar_shaders.hpp` & `includes/shell/top_bar_glyphs.hpp`: Shader sources and bitmap glyph definitions for rendering top bar text/indicators.
  - `includes/shell/top_bar.hpp` & `src/shell/top_bar.cpp`: `TopBar` rendering the top panel along with the formatted clock and battery status.
  - `includes/shell/icon_paths.hpp`: Search paths, `.desktop` candidate builders, and supported icon extensions for resolving system and custom application icons.
  - `includes/shell/bottom_bar/bottom_bar_config_loader.hpp` & `src/shell/bottom_bar/bottom_bar_config_loader.cpp`: Defines `RgbaColor`, `SlotShape` (`Box`, `Circle`), `HoverStyle` (`Pill`, `Outline`, `Corners`), and `BottomBarConfig`, and implements `load_bottom_bar_config()` to parse `bottom_bar.toml` with validation and fallback defaults.
  - `includes/shell/bottom_bar/bottom_bar_shaders.hpp`: OpenGL ES 2.0 vertex and fragment shaders for solid colored shapes (`kRectVertexShader`, `kRectFragmentShader`) and textured icons (`kIconVertexShader`, `kIconFragmentShader`).
  - `includes/shell/bottom_bar/bottom_bar.hpp` & `src/shell/bottom_bar/bottom_bar.cpp`: `BottomBar` managing shader programs, quad/circle/ring VBOs, and icon textures, tracking `hovered_slot_id_` (`set_hovered_slot()` / `hovered_slot()`), and drawing the bar, `"box"` or `"circle"` slots (`draw_rect()`, `draw_circle_fill()`, `draw_circle_ring()`), `"pill"`, `"outline"`, and `"corners"` hover styles (`draw_hover_corners()` with four curved arc segments on circles and corner brackets on boxes), and slot icons (`draw_icon()`).

## [0.0.2] - 2026-12-02

### Added
- **Display Mode Selection (`IDisplay` / `DrmDisplay`):** Added `DisplayMode`, `refresh_hz()`, `available_modes()`, and `set_mode(width, height, refresh_hz)` to query supported DRM connector modes and switch resolution/refresh rate at runtime.
- **Settings Display Page:** Added **Resolution** and **Refresh Rate** dropdown controls to `SettingsWindow` (`SettingsPage::Display`) and wired `DisplaySettingsState` / mode-change callbacks in `main.cpp`.
- **Slider Controls (`SliderControl`):** Integrated `SliderControl` sliders (`Bar Height`, `Icon Size`, `Slot Spacing`) on the **Bottom Bar** settings page with live `BottomBarConfig` callbacks and pointer press/drag/release tracking (`active_slider_index_`).
- **UTF-8 Font Atlas Support:** Updated `FontAtlas` to decode UTF-8 codepoints (`char32_t`) and rasterize `⌄` (`U+2304`) alongside ASCII glyphs (`32..126`) for dropdown indicators.
- **Dropdown Scrolling & Scrollbar:** Added visible-item capping (`max_visible_items_ = 5`), scroll offset calculation, wheel scrolling (`handle_pointer_wheel`), and a draggable/clickable right-side scrollbar to `DropdownOption`.

### Changed
- **Compositor Resize Handling:** Updated `main.cpp` to resize `TopBar`, `BottomBar`, `CursorRenderer`, `InputHandler`, and `SettingsWindow` via `set_screen_size` / `set_bounds` on display mode changes instead of reassigning non-movable GL renderers.

### Fixed
- **Out-of-Bounds Dropdown Focus:** Added `contains_popup`, `contains_any_open_popup`, and `has_open_dropdown` so dropdown popups extending outside `SettingsWindow` retain pointer hover, click selection, and input focus without closing prematurely or triggering underlying slots.