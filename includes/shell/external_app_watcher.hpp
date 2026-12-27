#pragma once

#include "compositor/widgets/taskbar_context_menu.hpp"
#include "shell/top_bar.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace nao::shell {
    struct DiscoveredApp {
        std::string id;           // derived from desktop id, wm_class, or executable basename
        std::string display_name; // from .desktop Name= or window/process name
        std::string exec_cmd;     // from .desktop Exec= (cleaned of %u/%f codes)
        std::string icon_path;    // from .desktop Icon= if present
        std::string source;       // "x11" or "proc"
        int pid = -1;
        std::vector<TaskbarMenuItem> desktop_actions; // parsed from .desktop [Desktop Action ...]
    };

    struct ExternalAppEvent {
        enum class Kind { Opened, Closed };
        Kind kind = Kind::Opened;
        DiscoveredApp app{};
    };

    class ExternalAppWatcher final {
    public:
        using EventCallback = std::function<void(const ExternalAppEvent&)>;

        ExternalAppWatcher();

        void set_on_event(EventCallback cb) { on_event_ = std::move(cb); }
        void set_x11_display_name(std::string display_name) { x11_display_name_ = std::move(display_name); }

        // Rescans desktop entries (optional/periodic) and live X11/proc apps; fires onOpen/onClose.
        void poll();

        const DiscoveredApp* find_app(const std::string& app_id) const noexcept;
        std::vector<TaskbarMenuItem> build_menu_for_app(const std::string& app_id) const;

    private:
        struct DesktopEntry {
            std::string id;
            std::string name;
            std::string exec;
            std::string icon;
            std::string binary_basename;
            std::vector<TaskbarMenuItem> actions;
        };

        void reload_desktop_entries();
        std::unordered_map<std::string, DiscoveredApp> discover_x11_apps() const;
        std::unordered_map<std::string, DiscoveredApp> discover_proc_apps() const;
        const DesktopEntry* match_desktop_entry(
            const std::string& wm_class,
            const std::string& exe_basename,
            const std::string& title
        ) const noexcept;

        std::string x11_display_name_;
        std::vector<DesktopEntry> desktop_entries_;
        std::unordered_map<std::string, DiscoveredApp> active_apps_;
        EventCallback on_event_;
    };
} // namespace nao::shell