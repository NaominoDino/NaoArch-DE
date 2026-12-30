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

## [0.0.3] - 2026-12-03

### Added
- **Shared GLES2 / 2D Rendering Infrastructure (`render/gl_program.hpp`)**: Centralized shader compilation and program linking (`try_link_program`), screen-to-NDC coordinate helpers (`to_ndc_x`, `to_ndc_y`), screen quad generation (`build_screen_quad`), and 2D overlay GL state management (`set_2d_overlay_state`).
- **GBM / EGL Context Module (`platform/gbm_egl_context.hpp`, `platform/gbm_egl_context.cpp`)**: Extracted GBM device/surface creation, EGL initialization/config/context setup, mode surface recreation, and front-buffer swap/lock/release lifecycle out of `DrmDisplay`.
- **Shared Config & File Parsing Module (`config/config_parse.hpp`, `config/config_parse.cpp`)**: Added reusable `read_trimmed_file`, `trim`, `to_lower`, `strip_comment_outside_quotes`, `unquote`, `parse_bool`, `parse_int`, and `parse_rgba_array` utilities.
- **Bottom Bar Painter (`shell/bottom_bar/bottom_bar_painter.hpp`, `shell/bottom_bar/bottom_bar_painter.cpp`)**: Separated 2D primitive/circle/ring/corner/outline/icon GL drawing and VBO management from slot layout, hover state, and icon loading in `BottomBar`.

### Changed
- **Renderers & Shaders**: Aligned `BackgroundRenderer`, `CursorRenderer`, `FontAtlas`, and `SettingsWindowShader` with the shared `render/gl_program.hpp` helpers.
- **DRM Display (`platform/display.hpp`, `platform/display.cpp`)**: Replaced hardcoded card probing in `init_drm()` with dynamic `/dev/dri/card*` candidate discovery, preferred-mode selection, and helper-based connector/CRTC selection, while delegating EGL/GBM surface lifecycle to `GbmEglContext`.
- **Input Handling (`platform/input_handler.hpp`, `platform/input_handler.cpp`, `platform/input/pointer_input.hpp`, `platform/input/pointer_input.cpp`, `platform/input/keyboard_input.hpp`, `platform/input/keyboard_input.cpp`)**: Consolidated pointer/touch position clamping, touch coordinate transformation, press/release/click emission, and `Rect::empty()` / `Rect::contains()` hit-testing.
- **Power Provider (`platform/power.hpp`, `platform/power.cpp`)**: Reused `nao::config::read_trimmed_file`, replaced throwing capacity parsing with `std::from_chars`, and added fallback formatting handling in `SysfsPowerProvider::format_clock`.
- **Shell & Layout (`shell/top_bar.cpp`, `shell/bottom_bar/bottom_bar.cpp`, `shell/bottom_bar/bottom_bar_config_loader.cpp`, `shell/layout.cpp`)**: Migrated `TopBar` and `BottomBar` to shared GL helpers and `Rect::empty()`, extracted slot/icon helpers, and delegated config parsing to `nao::config`.
- **Model & Interface Layer (`model/`, `interface/`)**: Tidied core domain/interface types and geometry helpers (`Rect::empty()`, `Rect::contains()`, `DisplayMode`, `IDisplay`, `IInputSource`, `ILayoutEngine`, `IPowerProvider`).

## [0.0.4] - 2026-12-09

### Added
- **Settings Window & Page Builders (`compositor/views/settings_window.hpp`, `compositor/views/settings_window.cpp`, `compositor/views/settings/`)**: Added `SettingsWindow` with sidebar navigation (`General`, `Top Bar`, `Bottom Bar`, `Display`, `Input`), scrollable content pane, row hover states, and live configuration callbacks.
- **Slider & Dropdown Widgets (`compositor/widgets/slider.hpp`, `compositor/widgets/slider.cpp`, `compositor/widgets/dropdown.hpp`, `compositor/widgets/dropdown.cpp`, `interface/i_settings_widget.hpp`)**: Added `SliderControl` for numeric/stepped settings (such as bar height, icon size, and slot spacing) and `DropdownOption` for selectable option lists with open/close state, out-of-bounds popup hit-testing (`contains_popup`, `contains_any_open_popup`, `has_open_dropdown`), wheel scrolling, and a draggable/clickable right-side scrollbar.
- **UTF-8 Font Atlas & Text Rendering (`render/font_atlas.hpp`, `render/font_atlas.cpp`)**: Added FreeType-backed `FontAtlas` rendering with UTF-8 codepoint decoding (`char32_t`), `⌄` (`U+2304`) dropdown indicator support, vertical clipping bounds, and text width measurement (`measure_text_width`).
- **Settings Shader (`compositor/views/settings_window_shader.hpp`, `compositor/views/settings_window_shader.cpp`)**: Added `SettingsWindowShader` for rendering 2D rectangles in the settings view and shell widgets.
- **Shared Settings Utilities & Scrollbar Drag Logic (`compositor/views/settings/settings_common.hpp`, `compositor/views/settings/settings_common.cpp`)**: Added `ScrollbarDragState`, `begin_scrollbar_drag`, and `compute_scrollbar_drag_scroll` alongside `compute_scrollbar_geometry`, `rect_overlaps_vertical_pane`, and row/dropdown/slider builder helpers.
- **Separated Settings Window Rendering (`compositor/views/settings/settings_window_draw.hpp`, `compositor/views/settings/settings_window_draw.cpp`)**: Extracted `SettingsWindowRenderView` and `draw_settings_window` to isolate OpenGL ES 2 overlay drawing, `ScissorGuard` clipping, navigation/row/widget/scrollbar rendering, and dropdown popups from `SettingsWindow`.
- **Shared Window Control Bar (`compositor/window_control_bar.hpp`, `compositor/window_control_bar.cpp`)**: Added `WindowControlAction`, `WindowControlBarLayout`, `WindowControlBarStyle`, `compute_window_control_bar_layout`, `hit_test_window_control_bar`, and `draw_window_control_bar` for top-bar Minimize, Fullscreen/Restore, and Close controls.

### Changed
- **Base `Window` Controls & Geometry (`compositor/window.hpp`, `compositor/window.cpp`)**: Added `minimized_`, `fullscreen_`, `restore_bounds_`, `hovered_control_action_`, `title_bar_height()`, `content_bounds()`, `minimize()`, `toggle_fullscreen(...)`, `close()`, `handle_control_bar_move(...)`, and `handle_control_bar_press(...)` so all windows inherit top-bar window actions.
- **`SettingsWindow` Modularization & Control Bar Integration (`compositor/views/settings_window.hpp`, `compositor/views/settings_window.cpp`)**:
  - Preserved active slider drag state (`was_dragging_slider` + `set_dragging(true)`) across layout rebuilds and guarded pointer handlers with `RebuildGuard` and `schedule_or_rebuild()`.
  - Replaced separate scrollbar drag fields with `ScrollbarDragState` and wired `begin_scrollbar_drag` and `compute_scrollbar_drag_scroll`.
  - Offset sidebar and content pane geometry below `title_bar_height()`, routed title-bar pointer move/press events before inner rows/widgets, and delegated rendering to `draw_settings_window`.

## [0.0.5] - 2026-12-11

### Added
- **Window Actions Module (`compositor/window_actions.hpp`, `compositor/window_actions.cpp`)**: Added `WindowState` (`bounds`, `restore_bounds`, `has_restore_bounds`, `visible`, `focused`, `minimized`, `fullscreen`) and standalone state helpers `apply_window_minimize`, `apply_window_toggle_fullscreen` (saving and restoring original window bounds), and `apply_window_exit`.
- **Multi-Window Controller & Title-Bar Dragging (`compositor/window_controller.hpp`, `compositor/window_controller.cpp`)**: Added `WindowController` to coordinate multiple windows, z-order (`bring_to_front`), focus flags (`sync_focus_flags`), display `screen_bounds_` updates, popup checks, pointer routing, back-to-front rendering, and title-bar dragging (`DragState` and `clamp_dragged_bounds`) for non-fullscreen windows.

### Changed
- **`Window` Base Class (`compositor/window.hpp`, `compositor/window.cpp`)**: Stored `WindowState state_`, exposed `control_bar_style()`, and delegated `minimize()`, `toggle_fullscreen(...)`, and `close()` to `window_actions`.
- **`SettingsWindow` & Entry Point (`compositor/views/settings_window.cpp`, `src/main.cpp`)**: Updated `SettingsWindow::draw` to read `fullscreen()` from the base class and wired `main.cpp` to manage `SettingsWindow` and display mode resizing through `WindowController`.

## [0.0.6] - 2026-12-11

### Added
- **Window Actions Module (`compositor/window_actions.hpp`, `compositor/window_actions.cpp`)**: Added `WindowState` (`bounds`, `restore_bounds`, `has_restore_bounds`, `visible`, `focused`, `minimized`, `fullscreen`) and standalone state helpers `apply_window_minimize`, `apply_window_toggle_fullscreen` (saving and restoring original window bounds), and `apply_window_exit`.
- **Multi-Window Controller & Title-Bar Dragging (`compositor/window_controller.hpp`, `compositor/window_controller.cpp`)**: Added `WindowController` to coordinate multiple windows, z-order (`bring_to_front`), focus flags (`sync_focus_flags`), display `screen_bounds_` updates, popup checks, pointer routing, back-to-front rendering, and title-bar dragging (`DragState` and `clamp_dragged_bounds`) for non-fullscreen windows.

### Changed
- **`Window` Base Class (`compositor/window.hpp`, `compositor/window.cpp`)**: Stored `WindowState state_`, exposed `control_bar_style()`, and delegated `minimize()`, `toggle_fullscreen(...)`, and `close()` to `window_actions`.
- **`SettingsWindow` & Entry Point (`compositor/views/settings_window.cpp`, `src/main.cpp`)**: Updated `SettingsWindow::draw` to read `fullscreen()` from the base class and wired `main.cpp` to manage `SettingsWindow` and display mode resizing through `WindowController`.

## [0.0.7] - 2026-12-13

### Added
- **Keyboard Shortcuts Configuration & Handler (`config/shortcuts.toml`, `includes/shell/shortcuts_config.hpp`, `src/shell/shortcuts_config.cpp`)**: Added `config/shortcuts.toml` defining `toggle_fullscreen` and `close_window` bindings, `ShortcutsConfig`, `load_shortcuts_config(...)`, and `handle_shortcut_key(...)` to toggle fullscreen or close the active visible window.
- **X11 Session & External Window Bridge (`platform/x11_session.*`, `platform/x11_display.*`, `platform/x11_external_window.*`, `platform/x11_event_poller.*`)**: Added X11 session/display setup and cleanup, external X11 window bridging (`MapNotify` / `DestroyNotify`), bounds saving/restoring, and client window geometry synchronization (`sync_client_geometry()`).

### Changed
- **Fullscreen Work-Area Bounds (`src/compositor/window_controller.cpp`)**: Updated `WindowController::toggle_fullscreen_window` and `handle_pointer_press` to constrain fullscreen bounds via `priority_manager_.constrain_window_bounds(...)` so fullscreen windows keep their control bar below `top_bar` instead of overlapping `y = 0`.
- **Window Minimize, Maximize & Dock Restoration (`compositor/window_controller.*`, `shell/bottom_bar/*`, `src/main.cpp`)**: Added minimize and maximize/fullscreen window state handling and wired `bottom_bar` slot resolution and restoration so minimized or background windows can be restored and brought to focus from the dock.
- **Window Top Control Bar (`compositor/window_control_bar.*`, `compositor/views/settings_window.cpp`, `platform/x11_external_window.cpp`)**: Finalized the window top control bar hit-testing, hover/fullscreen states, and rendering across internal windows and external X11 windows to prevent control-bar misalignment.
- **X11 Event Poller & Shortcut Grabs (`includes/platform/x11_event_poller.hpp`, `src/platform/x11_event_poller.cpp`)**: Added `on_key_press` to `X11PollerCallbacks`, detected `Mod1Mask` (`Alt`), grabbed `Alt+F4` and `Alt+Return` with modifier lock masks, and replaced deprecated `XKeycodeToKeysym` with `XkbKeycodeToKeysym`.
- **Session Entry Point (`src/main.cpp`)**: Loaded `config/shortcuts.toml` at startup, wired `on_key_press` into `x11_callbacks`, and added `Alt` state tracking with `KEY_ENTER` / `KEY_F4` mapping in the DRM `InputHandler` key callback.

## [0.0.8] - 2026-12-22

### Added
- **`InputBoxSettingsWidget` & `CheckboxSettingsWidget`** (`includes/compositor/views/settings/bottom_bar/app_widgets.hpp`) for Settings integration, including `ActionButtonSettingsWidget` support for `+` (add) and `-` (remove) app actions.
- **Keyboard character & navigation forwarding** for DRM/KMS input:
  - Added `codepoint` to `nao::platform::KeyEvent` (`includes/platform/input/input_events.hpp`).
  - Added `KeyboardInput::keycode_to_codepoint` (`includes/platform/input/keyboard_input.hpp`, `src/platform/input/keyboard_input.cpp`) with modifier tracking (`Ctrl`, `Alt`, `Shift`).
  - Added `handle_delete()`, `handle_move_cursor(int)`, and `handle_submit()` forwarding on `InputBoxSettingsWidget` to match `SettingsWindow` handlers.
- **Modular application architecture** split out of `main.cpp`:
  - `process_lifecycle` (`includes/app/process_lifecycle.hpp`, `src/app/process_lifecycle.cpp`) for signals, child PID tracking/cleanup, and command launching.
  - `shell_config` (`includes/app/shell_config.hpp`, `src/app/shell_config.cpp`) for env/display helpers, bounds calculation, work-area sync, and default app entries.
  - `AppController` (`includes/app/app_controller.hpp`, `src/app/app_controller.cpp`) for runtime orchestration, DRM input wiring, and frame rendering.

### Changed
- **Apps settings & Bottom Bar sync**: Added `AppController::sync_apps_from_entries()` to reconcile app entries by `id`, preserve metadata, update execution flags, and rebuild the taskbar layout immediately.
- **Layout & focus stability**: Kept `RebuildGuard` and `focused_input_key` restoration intact during layout rebuilds and screen metric updates.
- **Entry point**: Reduced `src/main.cpp` to a thin wrapper delegating execution to `AppController` and re-exec handoff on exit.

### Fixed
- **Compilation & member fixes**:
  - Updated battery state typing to `nao::platform::BatteryInfo` (`includes/platform/battery_info.hpp`).
  - Fixed `screen_h_` member references in `AppController` and included the DRM display header (`platform/drm_display.hpp`).
  - Wired DRM/KMS `KeyEvent` handling in `AppController::wire_drm_input()` to forward text, `Backspace`, `Delete`, arrow navigation, and `Enter` to `SettingsWindow` and trigger `needs_redraw_`.

## [0.0.9] - 2026-12-26

### Added
- **App Icon Selector (`IconBoxSettingsWidget`)**: Added an interactive icon box in each row of the Settings **Bottom Bar -> Apps** page, positioned ahead of the `exec` input field, and wired `PageBuildContext::open_icon_picker` to launch the picker anchored to the icon box.
- **Standalone `IconPickerWidget` (`includes/compositor/widgets/icon_picker.hpp`, `src/compositor/widgets/icon_picker.cpp`)**:
  - Tile-grid icon picker popup with row-based mouse wheel scrolling, selection highlighting, and outside-click dismissal.
  - Live app-specific search/filter bar (pre-seeded from the app's `exec` command stem with fallback to all candidates and a **Clear** button).
  - Bottom custom icon path input field with UTF-8 typing, cursor movement, backspace/delete, Enter-to-apply, and an **Apply** button.
  - Lazy GLES2 RGBA PNG texture cache (`libpng`) for tile thumbnails, with `SVG` / `?` text fallbacks for non-PNG or unreadable assets.
- **Build Dependency**: Added `libpng16` to `pkg_check_modules(NAO_DEPS ...)` in `CMakeLists.txt` so `naoarch-de` links against `libpng`.

### Changed
- **`src/compositor/views/settings/bottom_bar/apps_page.cpp`**: Recalculated row control widths (`icon_x`, `input_x`, `input_w`) to accommodate the icon selector and updated new app entry initialization to include the `icon` field.
- **`includes/compositor/views/settings/bottom_bar/app_widgets.hpp`**: Added `IconBoxSettingsWidget` with lifetime-guarded callbacks and hover/focus rendering.
- **`includes/compositor/views/settings_window.hpp` & `src/compositor/views/settings_window.cpp`**: Delegated popup open/close, hit-testing, wheel scrolling, keyboard editing, and rendering to `IconPickerWidget`, triggering `on_app_entries_changed_` and layout rebuilds on selection for real-time bottom bar synchronization.

### Fixed
- Resolved missing `IconBoxSettingsWidget` and `open_icon_picker_popup` declarations and fixed `PageBuildContext` callback ordering in `SettingsWindow::make_page_context()`.
- Fixed the `libpng` filler constant typo (`PNG_FILL_AFTER` -> `PNG_FILLER_AFTER`) in `IconPickerWidget`'s PNG loader.
- Fixed the `naoarch-de` link failure (`undefined reference to symbol 'png_get_valid@@PNG16_0'`) by linking `libpng16`.


## [0.1.0] - 2026-12-16

### Added

* **Window Border & Corner Drag-Resizing (`includes/compositor/window_actions.hpp`, `src/compositor/window_actions.cpp`)**:
  * Added `WindowResizeEdges` bitmask (`WindowResizeNone`, `WindowResizeLeft`, `WindowResizeRight`, `WindowResizeTop`, `WindowResizeBottom`) and `WindowResizeState`.
  * Added `hit_test_window_resize_edges()`, `begin_window_resize()`, and `compute_window_resized_bounds()` with minimum size clamping (`320x220`) and work-area bounds constraints.

* **Resize Edge Queries (`includes/compositor/window_controller.hpp`, `src/compositor/window_controller.cpp`)**:
  * Added `ResizeDragState` to `WindowController` (replacing file-local resize globals) and cleared transient resize state on window close/hide/minimize or pointer release.
  * Added `active_resize_edges()` and `hover_resize_edges()` so hover and active resize edges are resolved above open popups while respecting title-bar control buttons (`Minimize`, `ToggleFullscreen`, `Close`) and fullscreen windows.

* **Dynamic Resize Cursor Styles (`includes/render/cursor_renderer.hpp`, `src/render/cursor_renderer.cpp`, `includes/render/geometry/cursor_mesh.hpp`, `src/render/geometry/cursor_mesh.cpp`)**:
  * Added `CursorStyle` (`Arrow`, `ResizeHorizontal`, `ResizeVertical`, `ResizeDiagonalNWSE`, `ResizeDiagonalNESW`) with `set_style()` / `style()`.
  * Added NDC triangle builders for horizontal, vertical, and diagonal double-arrow resize cursors, and grew `CursorRenderer`'s dynamic VBO on demand in `upload_and_draw()`.

### Changed

* **`src/app/app_controller.cpp`**: Mapped `window_controller_.hover_resize_edges(pointer_x_, pointer_y_)` via `cursor_style_for_resize_edges()` and called `cursor_->set_style(...)` inside `render_frame()` prior to `cursor_->draw()`.

### Fixed

* Fixed border drag-resizing in DRM/KMS by routing edge/corner grabs ahead of title-bar drags and rebuilding `SettingsWindow` layouts on resize.
* Fixed `WindowController::handle_pointer_press()` title-button guard to check `WindowControlAction::ToggleFullscreen` instead of the non-existent `Maximize` enumerator.

## [0.1.1] - 2026-12-27

### Added
- Added `FocusChangedCallback` and `set_on_focus_changed()` to `WindowController` (`includes/compositor/window_controller.hpp`, `src/compositor/window_controller.cpp`) to notify callers when the top visible window changes.
- Added `X11ExternalWindow::focus_client()` (`includes/platform/x11_external_window.hpp`, `src/platform/x11_external_window.cpp`) with `XRaiseWindow`, `XSetInputFocus`, `WM_TAKE_FOCUS` `ClientMessage` dispatch, and a trapped `XSetErrorHandler` around `XSync` to prevent unmapped/destroyed X11 windows from aborting the compositor.

### Changed
- Updated `WindowController::sync_focus_flags()` (`src/compositor/window_controller.cpp`) to track `last_focused_window_`, guard against removed/hidden windows, and fire `on_focus_changed_` only on actual focus transitions.
- Wired `window_controller_.set_on_focus_changed(...)` in `AppController` (`src/app/app_controller.cpp`) so focused `X11ExternalWindow` instances receive `focus_client()`, while non-external/settings windows return X11 input focus to `X11Display::x_window()`.
- Updated `X11ExternalWindow::set_visible()` and `X11ExternalWindow::toggle_fullscreen()` (`src/platform/x11_external_window.cpp`) to preserve pre-fullscreen bounds, set `state_.focused = true`, sync client geometry, and re-apply X11 focus after state changes.
- Updated `X11EventPoller::poll_events()` (`src/platform/x11_event_poller.cpp`) to stop stealing X11 input focus back to `display_.x_window()` on `Expose` and on clicks targeting visible `X11ExternalWindow` clients (including after Firefox/complex X11 fullscreen toggles).
- Hardened `apply_window_toggle_fullscreen()` and `compute_window_resized_bounds()` (`src/compositor/window_actions.cpp`) with positive-bounds validation, `state.focused = true`, and full `work_area` edge clamping.

### Fixed
- Fixed keyboard input loss on external X11 applications (such as Firefox) after entering or exiting fullscreen mode.
- Fixed click-to-focus routing between external X11 windows and internal compositor views (`SettingsWindow`).
- Fixed window control-bar coordinate drift and edge-resize clamping across fullscreen/restore and move operations.

## [0.1.1] - 2026-12-30

### Sound
- **Audio Environment Preservation (`re-exec`)**: Added `nao::app::prepare_child_audio_env_and_drop_privs()` integration to preserve user audio/runtime environment variables (PipeWire/PulseAudio/ALSA, D-Bus, `XDG_RUNTIME_DIR`) when switching backends under `sudo`.
- **Device Enumeration & Active Sink Tracking**:
  - Logs discovered audio sinks on startup and backend switches (e.g., `[snd] refresh count=1 active='alsa_output.pci-0000_06_00.6.analog-stereo'`).
  - Ensures audio output remains active across DRM/KMS ↔ X11 `re-exec` transitions without requiring manual re-initialization.
- **Input/Feedback Coordination**: Verified pointer press logging (`[snd] press at ...`) aligns cleanly with UI settings triggers.

### Brightness
- **Backend-Safe Display Lifecycle**:
  - Ensured `DrmDisplay` releases the front framebuffer and closes `drm_fd_` cleanly before `re-exec`, preparing the graphics pipeline for brightness/backlight control handoff between DRM/KMS and X11.
- **Pending / Planned**:
  - Add unified backlight sysfs discovery (`/sys/class/backlight/*`) with smooth stepping and percentage clamping.
  - Persist brightness level across DRM/KMS ↔ X11 backend switches.
  - Surface brightness slider and quick-toggle controls in the Settings view.