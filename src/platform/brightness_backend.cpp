#include "platform/brightness_backend.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace nao::platform {
    namespace {
        constexpr const char* kSysfsBacklightRoot = "/sys/class/backlight";

        bool read_int_file(const std::filesystem::path& path, int& out) noexcept {
            std::ifstream ifs(path);
            if (!ifs.is_open()) {
                return false;
            }
            long long value = 0;
            if (!(ifs >> value)) {
                return false;
            }
            out = static_cast<int>(value);
            return true;
        }

        bool write_int_file(const std::filesystem::path& path, int value) noexcept {
            std::ofstream ofs(path, std::ios::out | std::ios::trunc);
            if (!ofs.is_open()) {
                return false;
            }
            ofs << value;
            ofs.flush();
            return ofs.good();
        }

        int raw_to_percent(int current, int max_val) noexcept {
            if (max_val <= 0) {
                return 0;
            }
            const double ratio = static_cast<double>(current) / static_cast<double>(max_val);
            const int pct = static_cast<int>(std::lround(ratio * 100.0));
            return std::clamp(pct, 0, 100);
        }

        int percent_to_raw(int percent, int max_val) noexcept {
            if (max_val <= 0) {
                return 0;
            }
            const int clamped_pct = std::clamp(percent, 0, 100);
            const double raw = (static_cast<double>(clamped_pct) / 100.0) * static_cast<double>(max_val);
            return std::clamp(static_cast<int>(std::lround(raw)), 0, max_val);
        }
    } // namespace

    BrightnessBackend::BrightnessBackend() {
        discover_device();
    }

    BrightnessBackend::BrightnessBackend(std::string device_path)
        : device_path_(std::move(device_path)) {
        if (device_path_.empty()) {
            discover_device();
            return;
        }

        const std::filesystem::path dir(device_path_);
        device_name_ = dir.filename().string();

        int max_val = 0;
        if (read_int_file(dir / "max_brightness", max_val) && max_val > 0) {
            cached_max_ = max_val;
        }
    }

    void BrightnessBackend::discover_device() {
        device_path_.clear();
        device_name_.clear();
        cached_max_ = 0;

        std::error_code ec;
        const std::filesystem::path root(kSysfsBacklightRoot);
        if (!std::filesystem::exists(root, ec) || !std::filesystem::is_directory(root, ec)) {
            return;
        }

        std::vector<std::filesystem::path> entries;
        for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
            if (ec) {
                break;
            }
            if (entry.is_symlink(ec) || entry.is_directory(ec)) {
                entries.push_back(entry.path());
            }
        }

        std::sort(entries.begin(), entries.end());

        for (const auto& candidate : entries) {
            int max_val = 0;
            int cur_val = 0;
            if (!read_int_file(candidate / "max_brightness", max_val) || max_val <= 0) {
                continue;
            }
            if (!read_int_file(candidate / "brightness", cur_val)) {
                continue;
            }

            device_path_ = candidate.string();
            device_name_ = candidate.filename().string();
            cached_max_ = max_val;
            return;
        }
    }

    bool BrightnessBackend::available() const noexcept {
        if (device_path_.empty()) {
            return false;
        }
        std::error_code ec;
        const std::filesystem::path dir(device_path_);
        return std::filesystem::exists(dir / "brightness", ec) &&
               std::filesystem::exists(dir / "max_brightness", ec);
    }

    nao::model::BrightnessStatus BrightnessBackend::query_status() const {
        nao::model::BrightnessStatus status{};
        status.device_name = device_name_;

        if (!available()) {
            return status;
        }

        const std::filesystem::path dir(device_path_);
        int max_val = cached_max_;
        if (!read_int_file(dir / "max_brightness", max_val) || max_val <= 0) {
            return status;
        }

        int cur_val = 0;
        if (!read_int_file(dir / "brightness", cur_val)) {
            return status;
        }

        cur_val = std::clamp(cur_val, 0, max_val);
        status.available = true;
        status.current = cur_val;
        status.max = max_val;
        status.percent = raw_to_percent(cur_val, max_val);
        return status;
    }

    bool BrightnessBackend::set_raw_brightness(int raw_value) const {
        if (!available()) {
            return false;
        }

        const std::filesystem::path dir(device_path_);
        int max_val = cached_max_;
        if (max_val <= 0 && !read_int_file(dir / "max_brightness", max_val)) {
            return false;
        }
        if (max_val <= 0) {
            return false;
        }

        const int clamped = std::clamp(raw_value, 0, max_val);
        return write_int_file(dir / "brightness", clamped);
    }

    bool BrightnessBackend::set_percent(int percent) const {
        if (!available()) {
            return false;
        }

        const std::filesystem::path dir(device_path_);
        int max_val = cached_max_;
        if (max_val <= 0 && !read_int_file(dir / "max_brightness", max_val)) {
            return false;
        }
        if (max_val <= 0) {
            return false;
        }

        const int raw = percent_to_raw(percent, max_val);
        return write_int_file(dir / "brightness", raw);
    }

    bool BrightnessBackend::step_percent(int delta_percent) const {
        const auto current = query_status();
        if (!current.available) {
            return false;
        }
        const int target = std::clamp(current.percent + delta_percent, 0, 100);
        return set_percent(target);
    }
} // namespace nao::platform