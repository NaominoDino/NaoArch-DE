#include "shell/external_app_watcher.hpp"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <utility>

namespace fs = std::filesystem;

namespace nao::shell {
    namespace {
        std::string trim_copy(std::string s) {
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
                s.erase(s.begin());
            }
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
                s.pop_back();
            }
            return s;
        }

        std::string lower_copy(std::string s) {
            for (char& c : s) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return s;
        }

        std::string strip_desktop_field_codes(const std::string& exec_raw) {
            std::string out;
            out.reserve(exec_raw.size());
            for (size_t i = 0; i < exec_raw.size(); ++i) {
                if (exec_raw[i] == '%' && i + 1 < exec_raw.size()) {
                    ++i;
                    continue;
                }
                out.push_back(exec_raw[i]);
            }
            return trim_copy(out);
        }

        std::string basename_from_exec(const std::string& exec_clean) {
            std::istringstream iss(exec_clean);
            std::string first;
            if (!(iss >> first)) {
                return {};
            }
            return fs::path(first).filename().string();
        }

        std::string sanitize_id(std::string raw) {
            raw = lower_copy(trim_copy(std::move(raw)));
            for (char& c : raw) {
                if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') {
                    c = '_';
                }
            }
            return raw;
        }

        std::vector<fs::path> desktop_search_dirs() {
            std::vector<fs::path> dirs;
            dirs.emplace_back("/usr/share/applications");
            dirs.emplace_back("/usr/local/share/applications");
            dirs.emplace_back("/var/lib/flatpak/exports/share/applications");

            if (const char* home = std::getenv("HOME"); home && *home) {
                const fs::path h(home);
                dirs.push_back(h / ".local/share/applications");
                dirs.push_back(h / ".local/share/flatpak/exports/share/applications");
            }
            return dirs;
        }

        std::string read_text_property(Display* dpy, Window win, Atom prop) {
            Atom actual_type = None;
            int actual_format = 0;
            unsigned long nitems = 0;
            unsigned long bytes_after = 0;
            unsigned char* data = nullptr;

            if (XGetWindowProperty(
                    dpy, win, prop, 0, 1024, False, AnyPropertyType,
                    &actual_type, &actual_format, &nitems, &bytes_after, &data) != Success || !data) {
                return {};
            }
            std::string result(reinterpret_cast<const char*>(data), nitems);
            XFree(data);
            while (!result.empty() && result.back() == '\0') {
                result.pop_back();
            }
            return result;
        }

        int read_window_pid(Display* dpy, Window win, Atom pid_atom) {
            if (pid_atom == None) {
                return -1;
            }
            Atom actual_type = None;
            int actual_format = 0;
            unsigned long nitems = 0;
            unsigned long bytes_after = 0;
            unsigned char* data = nullptr;

            if (XGetWindowProperty(
                    dpy, win, pid_atom, 0, 1, False, XA_CARDINAL,
                    &actual_type, &actual_format, &nitems, &bytes_after, &data) != Success || !data) {
                return -1;
            }
            int pid = -1;
            if (actual_format == 32 && nitems >= 1) {
                pid = static_cast<int>(*reinterpret_cast<const unsigned long*>(data));
            }
            XFree(data);
            return pid;
        }

        std::string read_pid_exe_basename(int pid) {
            if (pid <= 0) {
                return {};
            }
            std::error_code ec;
            const fs::path target = fs::read_symlink(fs::path("/proc") / std::to_string(pid) / "exe", ec);
            if (ec) {
                return {};
            }
            return target.filename().string();
        }
    } // namespace

    ExternalAppWatcher::ExternalAppWatcher() {
        if (const char* env_disp = std::getenv("DISPLAY"); env_disp && *env_disp) {
            x11_display_name_ = env_disp;
        }
        reload_desktop_entries();
    }

    void ExternalAppWatcher::reload_desktop_entries() {
        desktop_entries_.clear();
        std::error_code ec;

        for (const auto& dir : desktop_search_dirs()) {
            if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
                continue;
            }
            for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
                if (ec || !entry.is_regular_file(ec) || entry.path().extension() != ".desktop") {
                    continue;
                }
                std::ifstream in(entry.path());
                if (!in) {
                    continue;
                }

                DesktopEntry de;
                de.id = sanitize_id(entry.path().stem().string());

                std::string section;
                std::string actions_raw;
                std::unordered_map<std::string, std::string> action_names;
                std::unordered_map<std::string, std::string> action_execs;
                std::string line;

                while (std::getline(in, line)) {
                    line = trim_copy(line);
                    if (line.empty() || line[0] == '#') {
                        continue;
                    }
                    if (line.front() == '[' && line.back() == ']') {
                        section = line.substr(1, line.size() - 2);
                        continue;
                    }
                    const auto eq = line.find('=');
                    if (eq == std::string::npos) {
                        continue;
                    }
                    const std::string key = trim_copy(line.substr(0, eq));
                    const std::string val = trim_copy(line.substr(eq + 1));

                    if (section == "Desktop Entry") {
                        if (key == "Name" && de.name.empty()) {
                            de.name = val;
                        } else if (key == "Exec" && de.exec.empty()) {
                            de.exec = strip_desktop_field_codes(val);
                            de.binary_basename = basename_from_exec(de.exec);
                        } else if (key == "Icon" && de.icon.empty()) {
                            de.icon = val;
                        } else if (key == "Actions") {
                            actions_raw = val;
                        }
                    } else if (section.rfind("Desktop Action ", 0) == 0) {
                        const std::string act_id = section.substr(sizeof("Desktop Action ") - 1);
                        if (key == "Name") {
                            action_names[act_id] = val;
                        } else if (key == "Exec") {
                            action_execs[act_id] = strip_desktop_field_codes(val);
                        }
                    }
                }

                if (de.name.empty()) {
                    continue;
                }

                std::stringstream ss(actions_raw);
                std::string act;
                while (std::getline(ss, act, ';')) {
                    act = trim_copy(act);
                    if (act.empty()) {
                        continue;
                    }
                    const auto name_it = action_names.find(act);
                    if (name_it != action_names.end() && !name_it->second.empty()) {
                        de.actions.push_back(TaskbarMenuItem{
                            "action_" + sanitize_id(act),
                            name_it->second,
                            true,
                            false
                        });
                    }
                }

                desktop_entries_.push_back(std::move(de));
            }
        }
    }

    const ExternalAppWatcher::DesktopEntry* ExternalAppWatcher::match_desktop_entry(
        const std::string& wm_class,
        const std::string& exe_basename,
        const std::string& title
    ) const noexcept {
        const std::string cls_l = lower_copy(wm_class);
        const std::string exe_l = lower_copy(exe_basename);
        const std::string title_l = lower_copy(title);

        for (const auto& de : desktop_entries_) {
            if (!exe_l.empty() && !de.binary_basename.empty() && lower_copy(de.binary_basename) == exe_l) {
                return &de;
            }
            if (!cls_l.empty() && (de.id == sanitize_id(cls_l) || lower_copy(de.name) == cls_l)) {
                return &de;
            }
        }
        if (!title_l.empty()) {
            for (const auto& de : desktop_entries_) {
                if (!de.name.empty() && title_l.find(lower_copy(de.name)) != std::string::npos) {
                    return &de;
                }
            }
        }
        return nullptr;
    }

    std::unordered_map<std::string, DiscoveredApp> ExternalAppWatcher::discover_x11_apps() const {
        std::unordered_map<std::string, DiscoveredApp> found;
        if (x11_display_name_.empty()) {
            return found;
        }

        Display* dpy = XOpenDisplay(x11_display_name_.c_str());
        if (!dpy) {
            return found;
        }

        const Window root = DefaultRootWindow(dpy);
        const Atom client_list_atom = XInternAtom(dpy, "_NET_CLIENT_LIST", True);
        const Atom wm_name_atom = XInternAtom(dpy, "_NET_WM_NAME", True);
        const Atom utf8_atom = XInternAtom(dpy, "UTF8_STRING", True);
        const Atom pid_atom = XInternAtom(dpy, "_NET_WM_PID", True);

        if (client_list_atom != None) {
            Atom actual_type = None;
            int actual_format = 0;
            unsigned long nitems = 0;
            unsigned long bytes_after = 0;
            unsigned char* data = nullptr;

            if (XGetWindowProperty(
                    dpy, root, client_list_atom, 0, 256, False, XA_WINDOW,
                    &actual_type, &actual_format, &nitems, &bytes_after, &data) == Success && data) {
                const auto* wins = reinterpret_cast<const Window*>(data);
                const int self_pid = static_cast<int>(::getpid());

                for (unsigned long i = 0; i < nitems; ++i) {
                    const Window w = wins[i];
                    const int pid = read_window_pid(dpy, w, pid_atom);
                    if (pid == self_pid) {
                        continue;
                    }

                    std::string title = utf8_atom != None ? read_text_property(dpy, w, wm_name_atom) : std::string{};
                    if (title.empty()) {
                        char* legacy_name = nullptr;
                        if (XFetchName(dpy, w, &legacy_name) && legacy_name) {
                            title = legacy_name;
                            XFree(legacy_name);
                        }
                    }

                    std::string wm_class;
                    XClassHint hint{};
                    if (XGetClassHint(dpy, w, &hint)) {
                        if (hint.res_class) {
                            wm_class = hint.res_class;
                            XFree(hint.res_class);
                        }
                        if (hint.res_name) {
                            XFree(hint.res_name);
                        }
                    }

                    const std::string exe_base = read_pid_exe_basename(pid);
                    const DesktopEntry* de = match_desktop_entry(wm_class, exe_base, title);

                    DiscoveredApp app;
                    app.pid = pid;
                    app.source = "x11";
                    if (de) {
                        app.id = de->id;
                        app.display_name = de->name;
                        app.exec_cmd = de->exec;
                        app.icon_path = de->icon;
                        app.desktop_actions = de->actions;
                    } else {
                        const std::string basis = !wm_class.empty() ? wm_class : (!exe_base.empty() ? exe_base : title);
                        app.id = sanitize_id(basis);
                        app.display_name = !title.empty() ? title : basis;
                        app.exec_cmd = exe_base;
                    }

                    if (!app.id.empty()) {
                        found[app.id] = std::move(app);
                    }
                }
                XFree(data);
            }
        }

        XCloseDisplay(dpy);
        return found;
    }

    std::unordered_map<std::string, DiscoveredApp> ExternalAppWatcher::discover_proc_apps() const {
        std::unordered_map<std::string, DiscoveredApp> found;
        std::error_code ec;
        const fs::path proc_dir("/proc");
        if (!fs::exists(proc_dir, ec)) {
            return found;
        }

        const int self_pid = static_cast<int>(::getpid());

        for (const auto& entry : fs::directory_iterator(proc_dir, ec)) {
            if (ec || !entry.is_directory(ec)) {
                continue;
            }
            const std::string fname = entry.path().filename().string();
            if (fname.empty() || !std::all_of(fname.begin(), fname.end(), [](unsigned char c) {
                    return std::isdigit(c) != 0;
                })) {
                continue;
            }
            const int pid = std::atoi(fname.c_str());
            if (pid <= 1 || pid == self_pid) {
                continue;
            }

            // Skip kernel threads (empty cmdline).
            std::ifstream cmd_file(entry.path() / "cmdline", std::ios::binary);
            std::string cmd_raw((std::istreambuf_iterator<char>(cmd_file)), std::istreambuf_iterator<char>());
            if (cmd_raw.empty()) {
                continue;
            }

            const std::string exe_base = read_pid_exe_basename(pid);
            if (exe_base.empty()) {
                continue;
            }

            const DesktopEntry* de = match_desktop_entry({}, exe_base, {});
            if (!de) {
                continue; // Only surface recognized user apps from /proc to avoid background daemons.
            }

            DiscoveredApp app;
            app.id = de->id;
            app.display_name = de->name;
            app.exec_cmd = de->exec;
            app.icon_path = de->icon;
            app.source = "proc";
            app.pid = pid;
            app.desktop_actions = de->actions;
            found[app.id] = std::move(app);
        }
        return found;
    }

    void ExternalAppWatcher::poll() {
        auto current = discover_x11_apps();
        auto proc_apps = discover_proc_apps();
        for (auto& [id, app] : proc_apps) {
            current.try_emplace(id, std::move(app));
        }

        for (const auto& [id, app] : current) {
            if (!active_apps_.contains(id)) {
                active_apps_[id] = app;
                if (on_event_) {
                    on_event_(ExternalAppEvent{ExternalAppEvent::Kind::Opened, app});
                }
            }
        }

        for (auto it = active_apps_.begin(); it != active_apps_.end();) {
            if (!current.contains(it->first)) {
                ExternalAppEvent ev{ExternalAppEvent::Kind::Closed, it->second};
                it = active_apps_.erase(it);
                if (on_event_) {
                    on_event_(ev);
                }
            } else {
                ++it;
            }
        }
    }

    const DiscoveredApp* ExternalAppWatcher::find_app(const std::string& app_id) const noexcept {
        const auto it = active_apps_.find(app_id);
        return it != active_apps_.end() ? &it->second : nullptr;
    }

    std::vector<TaskbarMenuItem> ExternalAppWatcher::build_menu_for_app(const std::string& app_id) const {
        const DiscoveredApp* app = find_app(app_id);
        if (!app) {
            return {};
        }
        std::vector<TaskbarMenuItem> items = app->desktop_actions;
        items.push_back(TaskbarMenuItem{"hide_tray", "Hide Top-Bar Badge", true, false});
        if (app->pid > 0) {
            items.push_back(TaskbarMenuItem{"terminate_app", "Terminate Process", true, true});
        }
        return items;
    }
} // namespace nao::shell