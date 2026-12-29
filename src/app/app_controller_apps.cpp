#include "app/app_controller_apps.hpp"
#include "app/shell_config.hpp"
#include "compositor/window_priority.hpp"

#include <algorithm>
#include <cctype>
#include <csignal>
#include <iostream>
#include <utility>

namespace nao::app {
    namespace {
        bool contains_case_insensitive_local(std::string_view haystack, std::string_view needle) {
            if (needle.empty()) {
                return false;
            }
            auto it = std::search(
                haystack.begin(),
                haystack.end(),
                needle.begin(),
                needle.end(),
                [](unsigned char a, unsigned char b) {
                    return std::tolower(a) == std::tolower(b);
                }
            );
            return it != haystack.end();
        }
    } // namespace

    void sync_apps_from_entries(
        AppsModuleContext& ctx,
        const std::vector<nao::shell::AppEntryConfig>& updated
    ) {
        if (ctx.app_entries == nullptr || ctx.app_exec_enabled == nullptr || ctx.apps == nullptr) {
            return;
        }

        *ctx.app_entries = updated;
        ctx.app_exec_enabled->clear();

        std::vector<nao::model::AppConfigItem> next_apps;
        next_apps.reserve(updated.size());

        for (const auto& entry : updated) {
            (*ctx.app_exec_enabled)[entry.id] = entry.execution;

            auto it = std::find_if(
                ctx.apps->begin(),
                ctx.apps->end(),
                [&](const nao::model::AppConfigItem& app) { return app.id == entry.id; }
            );

            if (it != ctx.apps->end()) {
                nao::model::AppConfigItem kept = *it;
                kept.label = entry.label;
                kept.exec = entry.exec;
                if (!entry.icon.empty()) {
                    kept.icon = entry.icon;
                }
                next_apps.push_back(std::move(kept));
            } else {
                nao::model::AppConfigItem added{};
                added.id = entry.id;
                added.label = entry.label;
                added.exec = entry.exec;
                added.icon = entry.icon;
                next_apps.push_back(std::move(added));
            }
        }

        *ctx.apps = std::move(next_apps);
        if (ctx.bottom_bar != nullptr) {
            ctx.bottom_bar->set_apps(*ctx.apps);
        }
        rebuild_taskbar_layout(ctx);
        if (ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
    }

    void rebuild_taskbar_layout(AppsModuleContext& ctx) {
        if (ctx.layout_engine == nullptr || ctx.layout == nullptr ||
            ctx.metrics == nullptr || ctx.apps == nullptr || ctx.window_controller == nullptr) {
            return;
        }

        *ctx.layout = ctx.layout_engine->compute(ctx.screen_w, ctx.screen_h, *ctx.metrics, *ctx.apps);

        int next_x = ctx.layout->bottom_bar.x + ctx.layout->bottom_bar.w -
                     ctx.metrics->icon_size - ctx.metrics->spacing;
        const int slot_y = ctx.layout->bottom_bar.y +
                         std::max(0, (ctx.layout->bottom_bar.h - ctx.metrics->icon_size) / 2);

        for (const auto& win : ctx.window_controller->windows()) {
            if (win == nullptr || win->id() == "settings") {
                continue;
            }
            if (!win->visible() && !win->minimized()) {
                continue;
            }
            const bool already_in_slots = std::any_of(
                ctx.layout->app_slots.begin(),
                ctx.layout->app_slots.end(),
                [&](const nao::model::AppSlot& s) { return s.id == win->id(); }
            );
            if (already_in_slots) {
                continue;
            }
            nao::model::AppSlot win_slot{};
            win_slot.id = win->id();
            win_slot.label = win->title();
            win_slot.exec = {};
            win_slot.rect = nao::model::Rect{next_x, slot_y, ctx.metrics->icon_size, ctx.metrics->icon_size};
            ctx.layout->app_slots.push_back(std::move(win_slot));
            next_x -= (ctx.metrics->icon_size + ctx.metrics->spacing);
        }

        sync_window_work_area(*ctx.window_controller, *ctx.layout, *ctx.metrics);
        if (ctx.drm_input != nullptr && *ctx.drm_input != nullptr) {
            (*ctx.drm_input)->set_app_slots(ctx.layout->app_slots);
        }
    }

    void wire_bottom_bar_callbacks(AppsModuleContext& ctx) {
        if (ctx.bottom_bar == nullptr || ctx.window_controller == nullptr) {
            return;
        }

        ctx.bottom_bar->set_window_restore_resolver([&ctx](const nao::model::AppSlot& slot) -> std::string {
            for (const auto& win : ctx.window_controller->windows()) {
                if (win == nullptr) {
                    continue;
                }
                if (win->id() == slot.id ||
                    contains_case_insensitive_local(win->id(), slot.id) ||
                    contains_case_insensitive_local(win->title(), slot.label) ||
                    contains_case_insensitive_local(win->title(), slot.id)) {
                    return win->id();
                }
            }
            return {};
        });

        ctx.bottom_bar->set_window_restore_executor([&ctx](const std::string& win_id) -> bool {
            if (auto* win = ctx.window_controller->find_window(win_id)) {
                if (win->minimized() || !win->visible()) {
                    ctx.window_controller->show_window(win_id);
                } else {
                    ctx.window_controller->focus_window(win_id);
                }
                ctx.bottom_bar->set_hovered_slot({});
                rebuild_taskbar_layout(ctx);
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
                return true;
            }
            return false;
        });

        ctx.bottom_bar->set_launch_command_executor([&ctx](const std::string& cmd) {
            const std::string hovered = ctx.bottom_bar->hovered_slot();
            if (!hovered.empty() && ctx.app_exec_enabled != nullptr) {
                const auto it = ctx.app_exec_enabled->find(hovered);
                if (it != ctx.app_exec_enabled->end() && !it->second) {
                    std::cout << "[apps] execution disabled for id=" << hovered << "\n" << std::flush;
                    return;
                }
            }
            if (ctx.launch_app_command) {
                ctx.launch_app_command(cmd);
            }
        });
    }

    void handle_slot_click(
        AppsModuleContext& ctx,
        const nao::model::AppSlot& slot,
        double px,
        double py
    ) {
        if (ctx.context_menu == nullptr || ctx.window_controller == nullptr ||
            ctx.bottom_bar == nullptr || ctx.layout == nullptr || ctx.apps == nullptr) {
            return;
        }

        std::cout << "[click] id=" << slot.id
                  << " rect=(" << slot.rect.x << "," << slot.rect.y
                  << "," << slot.rect.w << "," << slot.rect.h << ")"
                  << " ptr=(" << px << "," << py << ")\n"
                  << std::flush;

        if (ctx.context_menu->is_open()) {
            return;
        }
        if (ctx.window_controller->contains_any_open_popup(px, py)) {
            return;
        }
        for (const auto& win : ctx.window_controller->windows()) {
            if (win != nullptr && win->contains(px, py)) {
                return;
            }
        }

        if (slot.id == "settings") {
            if (auto* win = ctx.window_controller->find_window("settings")) {
                const bool next_visible = !win->visible();
                if (next_visible) {
                    ctx.window_controller->show_window("settings");
                    ctx.bottom_bar->set_hovered_slot({});
                } else {
                    ctx.window_controller->hide_window("settings");
                }
                rebuild_taskbar_layout(ctx);
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
                std::cout << "[settings] visible=" << next_visible << "\n" << std::flush;
            }
            return;
        }

        const auto action = ctx.bottom_bar->handle_slot_click(ctx.layout->app_slots, px, py);
        if (action.restored_existing) {
            std::cout << "[window] restored existing window id=" << action.restored_window_id
                      << "\n" << std::flush;
            rebuild_taskbar_layout(ctx);
            if (ctx.needs_redraw != nullptr) {
                ctx.needs_redraw->store(true, std::memory_order_relaxed);
            }
            return;
        }

        std::string cmd = !action.launch_command.empty() ? action.launch_command : slot.exec;
        std::string label = slot.label;
        for (const auto& app : *ctx.apps) {
            if (app.id == slot.id) {
                if (cmd.empty()) {
                    cmd = app.exec;
                }
                if (label.empty()) {
                    label = app.label;
                }
                break;
            }
        }

        std::cout << "Clicked app slot id=" << slot.id
                  << " label=\"" << label << "\"\n" << std::flush;
    }

    void open_taskbar_context_menu(
        AppsModuleContext& ctx,
        const nao::model::AppSlot& slot
    ) {
        if (ctx.context_menu == nullptr || ctx.window_controller == nullptr ||
            ctx.bottom_bar == nullptr || ctx.external_watcher == nullptr) {
            return;
        }

        std::vector<nao::shell::TaskbarMenuItem> items;

        std::string matched_win_id;
        for (const auto& win : ctx.window_controller->windows()) {
            if (win == nullptr) {
                continue;
            }
            if (win->id() == slot.id ||
                contains_case_insensitive_local(win->id(), slot.id) ||
                contains_case_insensitive_local(win->title(), slot.label) ||
                contains_case_insensitive_local(win->title(), slot.id)) {
                matched_win_id = win->id();
                break;
            }
        }

        bool exec_enabled = true;
        if (ctx.app_exec_enabled != nullptr) {
            const auto exec_it = ctx.app_exec_enabled->find(slot.id);
            exec_enabled = (exec_it != ctx.app_exec_enabled->end()) ? exec_it->second : true;
        }

        items.push_back(nao::shell::TaskbarMenuItem{
            "launch",
            "Launch",
            exec_enabled && !slot.exec.empty(),
            false
        });

        if (!matched_win_id.empty()) {
            items.push_back(nao::shell::TaskbarMenuItem{"restore", "Focus / Restore", true, false});
            items.push_back(nao::shell::TaskbarMenuItem{"close_win", "Close Window", true, true});
        }

        items.push_back(nao::shell::TaskbarMenuItem{
            "toggle_exec",
            exec_enabled ? "Disable Execution" : "Enable Execution",
            true,
            false
        });

        auto external_items = ctx.external_watcher->build_menu_for_app(slot.id);
        items.insert(items.end(), external_items.begin(), external_items.end());

        ctx.context_menu->open(
            slot.id,
            std::move(items),
            slot.rect,
            nao::model::Rect{0, 0, ctx.screen_w, ctx.screen_h},
            [&ctx](const std::string& app_id, const std::string& item_id) {
                handle_context_menu_action(ctx, app_id, item_id);
            }
        );
        ctx.bottom_bar->set_hovered_slot({});
        if (ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
    }

    void handle_context_menu_action(
        AppsModuleContext& ctx,
        const std::string& app_id,
        const std::string& item_id
    ) {
        if (item_id == "launch") {
            if (ctx.apps != nullptr && ctx.launch_app_command) {
                for (const auto& app : *ctx.apps) {
                    if (app.id == app_id && !app.exec.empty()) {
                        ctx.launch_app_command(app.exec);
                        break;
                    }
                }
            }
        } else if (item_id == "restore" && ctx.window_controller != nullptr) {
            if (auto* win = ctx.window_controller->find_window(app_id)) {
                if (win->minimized() || !win->visible()) {
                    ctx.window_controller->show_window(app_id);
                } else {
                    ctx.window_controller->focus_window(app_id);
                }
            }
        } else if (item_id == "close_win" && ctx.window_controller != nullptr) {
            ctx.window_controller->close_window(app_id);
        } else if (item_id == "toggle_exec" && ctx.app_exec_enabled != nullptr && ctx.app_entries != nullptr) {
            const auto exec_it = ctx.app_exec_enabled->find(app_id);
            const bool cur_state = (exec_it != ctx.app_exec_enabled->end()) ? exec_it->second : true;
            const bool next_state = !cur_state;
            (*ctx.app_exec_enabled)[app_id] = next_state;
            for (auto& entry : *ctx.app_entries) {
                if (entry.id == app_id) {
                    entry.execution = next_state;
                }
            }
        } else if (item_id == "hide_tray" && ctx.remove_top_bar_tray_item) {
            ctx.remove_top_bar_tray_item(app_id);
        } else if (item_id == "terminate_app" && ctx.external_watcher != nullptr) {
            if (const auto* ext = ctx.external_watcher->find_app(app_id); ext != nullptr && ext->pid > 0) {
                ::kill(static_cast<pid_t>(ext->pid), SIGTERM);
            }
        }
        rebuild_taskbar_layout(ctx);
        if (ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
    }
} // namespace nao::app