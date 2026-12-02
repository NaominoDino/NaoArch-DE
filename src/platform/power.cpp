#include "platform/power.hpp"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace fs = std::filesystem;

namespace nao::platform {
    namespace {

    std::string read_trimmed_file(const fs::path& path) {
        std::ifstream file(path);
        if (!file.is_open()) {
            return {};
        }
        std::ostringstream buffer;
        buffer << file.rdbuf();
        std::string value = buffer.str();
        while (!value.empty() &&
            (value.back() == '\n' || value.back() == '\r' ||
                value.back() == ' ' || value.back() == '\t')) {
            value.pop_back();
        }
        return value;
    }

    } // namespace

    SysfsPowerProvider::SysfsPowerProvider(std::string device)
        : device_(std::move(device)) {}

    BatteryInfo SysfsPowerProvider::read_battery() const {
        const fs::path base = fs::path("/sys/class/power_supply") / device_;
        if (!fs::exists(base)) {
            return {};
        }

        BatteryInfo info;
        info.available = true;

        const std::string cap_raw = read_trimmed_file(base / "capacity");
        if (!cap_raw.empty()) {
            try {
                info.capacity = std::clamp(std::stoi(cap_raw), 0, 100);
            } catch (...) {
                info.capacity = 0;
            }
        }

        const std::string status_raw = read_trimmed_file(base / "status");
        info.status = status_raw.empty() ? "Unknown" : status_raw;
        return info;
    }

    std::string SysfsPowerProvider::format_clock(const std::string& fmt) const {
        const std::time_t now = std::time(nullptr);
        std::tm tm_local{};
        localtime_r(&now, &tm_local);

        char buf[128];
        if (std::strftime(buf, sizeof(buf), fmt.c_str(), &tm_local) == 0) {
            return "00:00";
        }
        return buf;
    }
} // namespace nao::platform