#include "platform/power.hpp"
#include "config/config_parse.hpp"

#include <algorithm>
#include <charconv>
#include <ctime>
#include <filesystem>
#include <string_view>
#include <utility>

namespace fs = std::filesystem;

namespace nao::platform {
    namespace {

    int parse_capacity(std::string_view raw) noexcept {
        int val = 0;
        const auto* begin = raw.data();
        const auto* end = raw.data() + raw.size();
        const auto [ptr, ec] = std::from_chars(begin, end, val);
        if (ec != std::errc{} || ptr == begin) {
            return 0;
        }
        return std::clamp(val, 0, 100);
    }

    } // namespace

    SysfsPowerProvider::SysfsPowerProvider(std::string device)
        : device_(std::move(device)) {}

    BatteryInfo SysfsPowerProvider::read_battery() const {
        const fs::path base = fs::path("/sys/class/power_supply") / device_;
        std::error_code ec;
        if (!fs::exists(base, ec) || ec) {
            return {};
        }

        BatteryInfo info;
        info.available = true;
        info.capacity = parse_capacity(config::read_trimmed_file(base / "capacity"));

        const std::string status_raw = config::read_trimmed_file(base / "status");
        info.status = status_raw.empty() ? "Unknown" : status_raw;
        return info;
    }

    std::string SysfsPowerProvider::format_clock(const std::string& fmt) const {
        const std::string effective_fmt = fmt.empty() ? std::string("%H:%M") : fmt;

        const std::time_t now = std::time(nullptr);
        std::tm tm_local{};
        localtime_r(&now, &tm_local);

        char buf[128];
        if (std::strftime(buf, sizeof(buf), effective_fmt.c_str(), &tm_local) == 0) {
            return "00:00";
        }
        return buf;
    }
} // namespace nao::platform