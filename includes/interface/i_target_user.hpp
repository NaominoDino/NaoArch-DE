#pragma once

#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <linux/vt.h>
#include <pwd.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace nao::app {
    struct TargetUser {
        uid_t uid = 0;
        gid_t gid = 0;
        std::string name;
        std::string home;
        bool valid = false;
    };

    namespace detail {
        inline bool parse_u32_env(const char* name, unsigned long& out) noexcept {
            const char* val = std::getenv(name);
            if (val == nullptr || val[0] == '\0') {
                return false;
            }
            char* end = nullptr;
            errno = 0;
            const unsigned long parsed = std::strtoul(val, &end, 10);
            if (errno != 0 || end == val || *end != '\0') {
                return false;
            }
            out = parsed;
            return true;
        }

        inline TargetUser resolve_active_tty_user() noexcept {
            const int fd = ::open("/dev/tty0", O_RDONLY | O_NOCTTY | O_CLOEXEC);
            if (fd < 0) {
                return {};
            }

            vt_stat state{};
            const int rc = ::ioctl(fd, VT_GETSTATE, &state);
            ::close(fd);
            if (rc != 0 || state.v_active <= 0) {
                return {};
            }

            const std::string tty_path = "/dev/tty" + std::to_string(state.v_active);
            struct stat st {};
            if (::stat(tty_path.c_str(), &st) != 0 || st.st_uid == 0) {
                return {};
            }

            TargetUser user;
            user.uid = st.st_uid;
            user.gid = st.st_gid;
            if (const passwd* pw = ::getpwuid(user.uid)) {
                if (pw->pw_name != nullptr) {
                    user.name = pw->pw_name;
                }
                if (pw->pw_dir != nullptr) {
                    user.home = pw->pw_dir;
                }
                user.gid = pw->pw_gid;
            }
            user.valid = !user.name.empty();
            return user;
        }

        inline bool file_owned_by_uid_nonempty(const std::filesystem::path& path, uid_t uid) noexcept {
            std::error_code ec;
            if (!std::filesystem::is_regular_file(path, ec) || std::filesystem::file_size(path, ec) == 0) {
                return false;
            }
            struct stat st {};
            if (::stat(path.c_str(), &st) != 0) {
                return false;
            }
            return st.st_uid == uid;
        }
    } // namespace detail

    inline TargetUser resolve_target_user() noexcept {
        if (::geteuid() != 0) {
            TargetUser self;
            self.uid = ::getuid();
            self.gid = ::getgid();
            if (const passwd* pw = ::getpwuid(self.uid)) {
                self.name = pw->pw_name ? pw->pw_name : "";
                self.home = pw->pw_dir ? pw->pw_dir : "";
            }
            self.valid = !self.name.empty();
            return self;
        }

        unsigned long sudo_uid = 0;
        unsigned long sudo_gid = 0;
        if (detail::parse_u32_env("SUDO_UID", sudo_uid) && sudo_uid != 0) {
            TargetUser user;
            user.uid = static_cast<uid_t>(sudo_uid);
            const bool has_gid = detail::parse_u32_env("SUDO_GID", sudo_gid) && sudo_gid != 0;
            user.gid = has_gid ? static_cast<gid_t>(sudo_gid) : ::getgid();
            if (const passwd* pw = ::getpwuid(user.uid)) {
                user.name = pw->pw_name ? pw->pw_name : "";
                user.home = pw->pw_dir ? pw->pw_dir : "";
                if (!has_gid) {
                    user.gid = pw->pw_gid;
                }
            }
            if (!user.name.empty()) {
                user.valid = true;
                return user;
            }
        }

        return detail::resolve_active_tty_user();
    }

    inline std::string resolve_user_xauthority(const TargetUser& user) {
        namespace fs = std::filesystem;

        const char* env_auth = std::getenv("XAUTHORITY");
        if (env_auth != nullptr && env_auth[0] != '\0') {
            const fs::path env_path(env_auth);
            if (detail::file_owned_by_uid_nonempty(env_path, user.uid)) {
                return env_path.string();
            }
        }

        const std::string runtime_dir = "/run/user/" + std::to_string(user.uid);
        const fs::path runtime_auth = fs::path(runtime_dir) / "Xauthority";
        if (detail::file_owned_by_uid_nonempty(runtime_auth, user.uid)) {
            return runtime_auth.string();
        }

        if (!user.home.empty()) {
            const fs::path home_auth = fs::path(user.home) / ".Xauthority";
            if (detail::file_owned_by_uid_nonempty(home_auth, user.uid)) {
                return home_auth.string();
            }
        }

        std::error_code ec;
        const fs::path run_user_dir(runtime_dir);
        if (fs::exists(run_user_dir, ec) && fs::is_directory(run_user_dir, ec)) {
            for (const auto& entry : fs::directory_iterator(run_user_dir, ec)) {
                if (ec) {
                    break;
                }
                const std::string fname = entry.path().filename().string();
                if (fname.rfind("xauth", 0) == 0 && detail::file_owned_by_uid_nonempty(entry.path(), user.uid)) {
                    return entry.path().string();
                }
            }
        }

        return {};
    }
} // namespace nao::app