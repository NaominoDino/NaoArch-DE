#include "shell/top_bar/sound_controller.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <utility>

#include <pwd.h>
#include <unistd.h>

// Device id format decides the backend:
//   "hw:N" = ALSA card, all digits = wpctl, anything else = pactl sink name.
namespace nao::shell {
    namespace {
        using Item = nao::model::AudioDeviceItem;

        struct Result {
            std::vector<Item> devices;
            std::string active_id;
            int volume = -1;     // -1: unknown
            int muted = -1;      // -1: unknown
            bool from_server = false;
        };

        std::string trim(const std::string& s) {
            const auto a = s.find_first_not_of(" \t\r\n");
            if (a == std::string::npos) return {};
            return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
        }

        bool digits(const std::string& s) {
            return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
        }

        std::string quote(const std::string& s) {
            std::string out = "'";
            for (char c : s) {
                if (c == '\'') out += "'\\''";
                else out += c;
            }
            return out + "'";
        }

        // Under sudo, run as the desktop user so we reach their PipeWire.
        std::string wrap(const std::string& cmd) {
            std::string prefix;
            std::string uid = std::to_string(::getuid());
            if (const char* s = std::getenv("SUDO_UID"); ::geteuid() == 0 && s && digits(s)) {
                uid = s;
                if (const passwd* pw = ::getpwuid(static_cast<uid_t>(std::stoul(uid)))) {
                    prefix = "runuser -u " + quote(pw->pw_name) + " -- ";
                }
            }
            const char* xdg = std::getenv("XDG_RUNTIME_DIR");
            const std::string runtime = (xdg && *xdg && ::geteuid() != 0) ? xdg : "/run/user/" + uid;
            return prefix + "env LC_NUMERIC=C XDG_RUNTIME_DIR=" + quote(runtime) +
                   " DBUS_SESSION_BUS_ADDRESS=" + quote("unix:path=" + runtime + "/bus") + " " + cmd;
        }

        std::string capture(const std::string& cmd) {
            std::string out;
            FILE* pipe = ::popen(wrap(cmd + " 2>/dev/null").c_str(), "r");
            if (!pipe) return out;
            std::array<char, 512> buf{};
            while (std::fgets(buf.data(), static_cast<int>(buf.size()), pipe)) out += buf.data();
            ::pclose(pipe);
            return out;
        }

        bool run(const std::string& cmd) {
            const bool ok = std::system(wrap(cmd + " >/dev/null 2>&1").c_str()) == 0;
            if (!ok) std::cerr << "[snd] failed: " << cmd << "\n";
            return ok;
        }

        bool probe_alsa_mixer(const std::string& card_idx, int& out_vol, bool& out_muted) {
            const std::string cmd = card_idx.empty()
                ? "amixer sget Master"
                : ("amixer -c " + quote(card_idx) + " sget Master");
            const std::string out = capture(cmd);
            if (out.empty()) return false;

            std::istringstream iss(out);
            std::string line;
            bool in_master = false;
            bool found_any = false;

            while (std::getline(iss, line)) {
                const std::string t = trim(line);
                if (t.rfind("Simple mixer control ", 0) == 0) {
                    in_master = (t.find("'Master'") != std::string::npos);
                    continue;
                }
                if (!in_master) continue;
                if (t.rfind("Capture ", 0) == 0 || t.rfind("Capabilities:", 0) == 0) continue;

                const auto pct = t.find('%');
                if (pct != std::string::npos &&
                    (t.find("Playback") != std::string::npos ||
                     t.find("Mono:") != std::string::npos ||
                     t.find("Front ") != std::string::npos)) {
                    size_t start = pct;
                    while (start > 0 && std::isdigit(static_cast<unsigned char>(t[start - 1]))) {
                        --start;
                    }
                    if (start < pct) {
                        out_vol = std::clamp(std::atoi(t.c_str() + start), 0, 100);
                        found_any = true;
                    }
                }
                if (t.find("[off]") != std::string::npos) {
                    out_muted = true;
                    found_any = true;
                } else if (t.find("[on]") != std::string::npos) {
                    out_muted = false;
                    found_any = true;
                }
            }
            return found_any;
        }

        Result probe_pactl() {
            Result res;
            const std::string def = trim(capture("pactl get-default-sink"));
            std::istringstream in(capture("env LC_ALL=C.UTF-8 pactl list sinks"));
            std::string line, name;
            bool is_default = false;
            while (std::getline(in, line)) {
                const std::string t = trim(line);
                if (t.rfind("Sink #", 0) == 0) {
                    name.clear();
                    is_default = false;
                } else if (t.rfind("Name:", 0) == 0) {
                    name = trim(t.substr(5));
                    if (name == "auto_null") name.clear();  // dummy output
                    is_default = !name.empty() && name == def;
                    if (!name.empty()) res.devices.push_back({name, name, is_default});
                } else if (name.empty()) {
                    continue;
                } else if (t.rfind("Description:", 0) == 0) {
                    res.devices.back().label = trim(t.substr(12));
                } else if (is_default && t.rfind("Mute:", 0) == 0) {
                    res.muted = trim(t.substr(5)) == "yes" ? 1 : 0;
                } else if (is_default && t.rfind("Volume:", 0) == 0) {
                    const auto pct = t.find('%');
                    const auto slash = t.rfind('/', pct);
                    if (pct != std::string::npos && slash != std::string::npos) {
                        res.volume = std::atoi(t.c_str() + slash + 1);
                    }
                }
            }
            res.from_server = !res.devices.empty();
            return res;
        }

        Result probe_wpctl() {
            Result res;
            std::istringstream in(capture("wpctl status"));
            std::string line;
            bool audio = false, sinks = false;
            while (std::getline(in, line)) {
                if (trim(line) == "Audio") { audio = true; continue; }
                if (trim(line) == "Video") break;
                if (!audio) continue;
                if (line.find("Sinks:") != std::string::npos) { sinks = true; continue; }
                if (line.find("Sources:") != std::string::npos) break;
                const auto vol = line.find("[vol:");
                const auto dot = line.find('.');
                if (!sinks || vol == std::string::npos || dot >= vol) continue;
                auto start = dot;
                while (start > 0 && std::isdigit(static_cast<unsigned char>(line[start - 1]))) --start;
                const std::string id = line.substr(start, dot - start);
                const std::string label = trim(line.substr(dot + 1, vol - dot - 1));
                const std::string info = capture("wpctl inspect " + quote(id));
                if (!digits(id) || info.find("auto_null") != std::string::npos) continue;
                const bool is_default = line.find('*') < start;
                res.devices.push_back({id, label, is_default});
                if (is_default) {
                    res.volume = static_cast<int>(std::atof(line.c_str() + vol + 5) * 100 + 0.5);
                    res.muted = line.find("MUTED", vol) != std::string::npos ? 1 : 0;
                }
            }
            res.from_server = !res.devices.empty();
            return res;
        }

        // Last resort: what the kernel sees, readable without any permissions.
        Result probe_alsa() {
            Result res;
            std::ifstream cards("/proc/asound/cards");
            std::string line;
            while (std::getline(cards, line)) {
                const auto open = line.find('[');
                const auto dash = line.find(" - ");
                const std::string idx = trim(line.substr(0, open));
                if (open == std::string::npos || !digits(idx)) continue;
                std::string label = dash == std::string::npos ? "card " + idx : line.substr(dash + 3);
                const std::string node = "/dev/snd/controlC" + idx;
                label += ::access(node.c_str(), R_OK | W_OK) == 0 ? " (ALSA)" : " (no access)";
                res.devices.push_back({"hw:" + idx, label, false});
            }
            res.from_server = false;
            return res;
        }

        Result probe_server() {
            Result res = probe_pactl();
            return res.devices.empty() ? probe_wpctl() : res;
        }

        Result discover() {
            static bool restarted = false;
            Result res = probe_server();
            if (res.devices.empty() && !restarted) {
                restarted = true;
                std::cerr << "[snd] no real sink, restarting wireplumber\n";
                run("systemctl --user restart wireplumber.service");
                ::usleep(1000000);
                res = probe_server();
            }
            if (res.devices.empty()) res = probe_alsa();
            if (!res.devices.empty()) {
                auto it = std::find_if(res.devices.begin(), res.devices.end(),
                                       [](const Item& d) { return d.active; });
                if (it == res.devices.end()) it = res.devices.begin();
                it->active = true;
                res.active_id = it->id;
            }
            return res;
        }
    } // namespace

    SoundController::SoundController() { refresh_devices(); }

    void SoundController::set_on_state_changed(StateChangedCallback cb) {
        on_state_changed_ = std::move(cb);
    }

    void SoundController::notify_state_changed() {
        if (on_state_changed_) on_state_changed_(state_);
    }

    std::vector<Item> SoundController::query_devices_backend(std::string& out_default_id) const {
        Result res = discover();
        out_default_id = res.active_id;
        return res.devices;
    }

    bool SoundController::refresh_devices() {
        const Result res = discover();
        state_.devices = res.devices;

        const bool has_pinned = !pinned_device_id_.empty();
        const bool pinned_exists = has_pinned &&
            std::any_of(state_.devices.begin(), state_.devices.end(),
                         [&](const Item& d) { return d.id == pinned_device_id_; });

        if (pinned_exists) {
            state_.active_device_id = pinned_device_id_;
        } else {
            if (has_pinned) pinned_device_id_.clear();
            state_.active_device_id = res.active_id;
        }

        for (auto& d : state_.devices) {
            d.active = (d.id == state_.active_device_id);
        }

        if (!res.from_server && state_.active_device_id.rfind("hw:", 0) == 0) {
            int alsa_vol = -1;
            bool alsa_muted = false;
            const std::string card_idx = state_.active_device_id.substr(3);
            if (probe_alsa_mixer(card_idx, alsa_vol, alsa_muted)) {
                if (alsa_vol >= 0) state_.volume_percent = alsa_vol;
                state_.muted = alsa_muted;
            }
        } else {
            if (res.volume >= 0) state_.volume_percent = std::clamp(res.volume, 0, 100);
            if (res.muted >= 0) state_.muted = res.muted == 1;
        }

        std::cerr << "[snd] refresh count=" << res.devices.size()
                  << " active='" << state_.active_device_id << "'\n";
        notify_state_changed();
        return !res.devices.empty();
    }

    bool SoundController::apply_volume_backend(int percent) const {
        const std::string& id = state_.active_device_id;
        const std::string value = std::to_string(std::clamp(percent, 0, 100)) + "%";
        if (id.rfind("hw:", 0) == 0) return run("amixer -c " + quote(id.substr(3)) + " sset Master " + value);
        if (digits(id)) return run("wpctl set-volume " + id + " " + value);
        return run("pactl set-sink-volume " + quote(id.empty() ? "@DEFAULT_SINK@" : id) + " " + value);
    }

    bool SoundController::apply_mute_backend(bool muted) const {
        const std::string& id = state_.active_device_id;
        const std::string flag = muted ? "1" : "0";
        if (id.rfind("hw:", 0) == 0) {
            return run("amixer -c " + quote(id.substr(3)) + " sset Master " + (muted ? "mute" : "unmute"));
        }
        if (digits(id)) return run("wpctl set-mute " + id + " " + flag);
        return run("pactl set-sink-mute " + quote(id.empty() ? "@DEFAULT_SINK@" : id) + " " + flag);
    }

    bool SoundController::apply_default_device_backend(const std::string& id) const {
        if (id.empty() || id.rfind("hw:", 0) == 0) return false;
        if (digits(id)) return run("wpctl set-default " + id);
        return run("pactl set-default-sink " + quote(id));
    }

    bool SoundController::set_active_device(const std::string& device_id) {
        if (device_id.empty()) return false;

        pinned_device_id_ = device_id;
        state_.active_device_id = device_id;
        for (auto& dev : state_.devices) {
            dev.active = (dev.id == device_id);
        }

        if (device_id.rfind("hw:", 0) == 0) {
            int alsa_vol = -1;
            bool alsa_muted = false;
            if (probe_alsa_mixer(device_id.substr(3), alsa_vol, alsa_muted)) {
                if (alsa_vol >= 0) state_.volume_percent = alsa_vol;
                state_.muted = alsa_muted;
            }
            notify_state_changed();
            return true;
        }

        (void)apply_default_device_backend(device_id);
        notify_state_changed();
        return true;
    }

    bool SoundController::set_volume(int percent, bool apply_backend) {
        const int clamped = std::clamp(percent, 0, 100);
        const bool changed = state_.volume_percent != clamped;
        state_.volume_percent = clamped;
        if (apply_backend) apply_volume_backend(clamped);
        if (changed) notify_state_changed();
        return changed;
    }

    void SoundController::flush_volume_backend() { apply_volume_backend(state_.volume_percent); }

    bool SoundController::step_volume(int delta) { return set_volume(state_.volume_percent + delta); }

    bool SoundController::toggle_mute() { return set_muted(!state_.muted); }

    bool SoundController::set_muted(bool muted) {
        if (state_.muted == muted) return false;
        state_.muted = muted;
        apply_mute_backend(muted);
        notify_state_changed();
        return true;
    }

    bool SoundController::set_hovered(bool hovered) {
        if (state_.hovered == hovered) return false;
        state_.hovered = hovered;
        notify_state_changed();
        return true;
    }

    bool SoundController::set_popup_open(bool open) {
        if (state_.popup_open == open) return false;
        state_.popup_open = open;
        if (open) refresh_devices();
        else state_.dragging_volume = false;
        notify_state_changed();
        return true;
    }

    bool SoundController::toggle_popup() { return set_popup_open(!state_.popup_open); }

    bool SoundController::set_dragging_volume(bool dragging) {
        if (state_.dragging_volume == dragging) return false;
        state_.dragging_volume = dragging;
        notify_state_changed();
        return true;
    }
} // namespace nao::shell