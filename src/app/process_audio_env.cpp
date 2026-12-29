#include "app/process_audio_env.hpp"

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <grp.h>
#include <pwd.h>
#include <string>
#include <sys/types.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace nao::app {
    namespace {
        bool exists_no_throw(const std::string& path) noexcept {
            std::error_code ec;
            return fs::exists(path, ec);
        }
    } // namespace

    void prepare_child_audio_env_and_drop_privs() noexcept {
        const char* suid_env = std::getenv("SUDO_UID");
        const char* sgid_env = std::getenv("SUDO_GID");
        const char* sudo_user = std::getenv("SUDO_USER");

        std::string uid_str;
        if (suid_env != nullptr && *suid_env != '\0') {
            uid_str = suid_env;
        } else {
            uid_str = std::to_string(::getuid());
        }

        std::string runtime_dir;
        if (const char* xdg = std::getenv("XDG_RUNTIME_DIR");
            xdg != nullptr && *xdg != '\0' && exists_no_throw(xdg)) {
            runtime_dir = xdg;
        } else if (!uid_str.empty() && uid_str != "0") {
            const std::string candidate = "/run/user/" + uid_str;
            if (exists_no_throw(candidate)) {
                runtime_dir = candidate;
            }
        }

        if (!runtime_dir.empty()) {
            ::setenv("XDG_RUNTIME_DIR", runtime_dir.c_str(), 1);
            ::setenv("PIPEWIRE_RUNTIME_DIR", runtime_dir.c_str(), 1);

            const std::string pulse_sock = runtime_dir + "/pulse/native";
            if (exists_no_throw(pulse_sock)) {
                ::setenv("PULSE_SERVER", ("unix:" + pulse_sock).c_str(), 1);
            }
            if (exists_no_throw(runtime_dir + "/pipewire-0")) {
                ::setenv("PIPEWIRE_REMOTE", "pipewire-0", 1);
            }
            const std::string bus_sock = runtime_dir + "/bus";
            if (exists_no_throw(bus_sock)) {
                ::setenv("DBUS_SESSION_BUS_ADDRESS", ("unix:path=" + bus_sock).c_str(), 1);
            }
        }

        if (::geteuid() == 0 && suid_env != nullptr && *suid_env != '\0') {
            const uid_t uid = static_cast<uid_t>(std::strtoul(suid_env, nullptr, 10));
            if (uid != 0) {
                const passwd* pw = nullptr;
                if (sudo_user != nullptr && *sudo_user != '\0') {
                    pw = ::getpwnam(sudo_user);
                }
                if (pw == nullptr) {
                    pw = ::getpwuid(uid);
                }

                if (pw != nullptr) {
                    if (pw->pw_dir != nullptr && *pw->pw_dir != '\0') {
                        ::setenv("HOME", pw->pw_dir, 1);
                    }
                    if (pw->pw_name != nullptr && *pw->pw_name != '\0') {
                        ::setenv("USER", pw->pw_name, 1);
                        ::setenv("LOGNAME", pw->pw_name, 1);
                        const gid_t grp = (sgid_env != nullptr && *sgid_env != '\0')
                            ? static_cast<gid_t>(std::strtoul(sgid_env, nullptr, 10))
                            : pw->pw_gid;
                        (void)::initgroups(pw->pw_name, grp);
                    }
                }

                if (sgid_env != nullptr && *sgid_env != '\0') {
                    const gid_t gid = static_cast<gid_t>(std::strtoul(sgid_env, nullptr, 10));
                    (void)::setgid(gid);
                } else if (pw != nullptr) {
                    (void)::setgid(pw->pw_gid);
                }
                (void)::setuid(uid);
            }
        }
    }
} // namespace nao::app