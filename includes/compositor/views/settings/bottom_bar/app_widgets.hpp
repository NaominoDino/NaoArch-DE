#pragma once

#include "compositor/views/settings/settings_common.hpp"
#include "compositor/widgets/checkbox.hpp"
#include "compositor/widgets/input_box.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace nao::shell {
    class InputBoxSettingsWidget final : public ISettingsWidget {
    public:
        InputBoxSettingsWidget(
            std::string key,
            nao::model::Rect bounds,
            std::string prefix,
            std::string value,
            std::shared_ptr<nao::render::FontAtlas> font_atlas,
            std::function<void(const std::string&)> on_change
        )
            : key_(std::move(key)),
            label_(prefix),
            bounds_(bounds),
            font_atlas_(std::move(font_atlas)),
            box_(key_, bounds, std::move(value)) {
            box_.set_prefix(std::move(prefix));
            box_.set_on_change(std::move(on_change));
        }

        const std::string& key() const noexcept override { return key_; }
        const std::string& label() const noexcept override { return label_; }
        const nao::model::Rect& bounds() const noexcept override { return bounds_; }
        void set_bounds(nao::model::Rect b) noexcept override {
            bounds_ = b;
            box_.set_bounds(b);
        }

        void set_on_any_changed(std::function<void()> cb) override { on_changed_ = std::move(cb); }

        bool handle_pointer_move(double px, double py) noexcept override {
            return box_.handle_pointer_move(px, py);
        }

        bool handle_pointer_press(double px, double py) override {
            const bool hit = box_.handle_pointer_press(px, py);
            if (hit) {
                auto cb = on_changed_;
                if (cb) {
                    cb();
                }
            }
            return hit;
        }

        void handle_pointer_release() noexcept override {}

        bool handle_char(uint32_t codepoint) {
            if (!box_.handle_char(codepoint)) {
                return false;
            }
            auto cb = on_changed_;
            if (cb) {
                cb();
            }
            return true;
        }

        bool handle_backspace() {
            if (!box_.handle_backspace()) {
                return false;
            }
            auto cb = on_changed_;
            if (cb) {
                cb();
            }
            return true;
        }

        bool handle_delete() {
            if (!box_.handle_delete()) {
                return false;
            }
            auto cb = on_changed_;
            if (cb) {
                cb();
            }
            return true;
        }

        bool handle_move_cursor(int delta) noexcept {
            return box_.handle_move_cursor(delta);
        }

        bool handle_submit() {
            if (!box_.handle_submit()) {
                return false;
            }
            auto cb = on_changed_;
            if (cb) {
                cb();
            }
            return true;
        }

        bool focused() const noexcept { return box_.focused(); }
        void set_focused(bool f) noexcept { box_.set_focused(f); }

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& shader
        ) const override {
            box_.draw(screen_w, screen_h, shader, font_atlas_.get());
        }

    private:
        std::string key_;
        std::string label_;
        nao::model::Rect bounds_{};
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        InputBox box_;
        std::function<void()> on_changed_;
    };

    class CheckboxSettingsWidget final : public ISettingsWidget {
    public:
        CheckboxSettingsWidget(
            std::string key,
            nao::model::Rect bounds,
            std::string label,
            bool checked,
            std::shared_ptr<nao::render::FontAtlas> font_atlas,
            std::function<void(bool)> on_toggle
        )
            : key_(std::move(key)),
            label_(label),
            bounds_(bounds),
            font_atlas_(std::move(font_atlas)),
            alive_(std::make_shared<bool>(true)),
            checkbox_(key_, bounds, std::move(label), checked) {
            auto alive = alive_;
            checkbox_.set_on_toggle([this, alive, cb = std::move(on_toggle)](bool next_val) {
                if (!alive || !*alive) {
                    return;
                }
                if (cb) {
                    cb(next_val);
                }
                if (!*alive) {
                    return;
                }
                auto notify = on_changed_;
                if (notify) {
                    notify();
                }
            });
        }

        ~CheckboxSettingsWidget() override {
            if (alive_) {
                *alive_ = false;
            }
        }

        const std::string& key() const noexcept override { return key_; }
        const std::string& label() const noexcept override { return label_; }
        const nao::model::Rect& bounds() const noexcept override { return bounds_; }
        void set_bounds(nao::model::Rect b) noexcept override {
            bounds_ = b;
            checkbox_.set_bounds(b);
        }

        void set_on_any_changed(std::function<void()> cb) override { on_changed_ = std::move(cb); }

        bool handle_pointer_move(double px, double py) noexcept override {
            return checkbox_.handle_pointer_move(px, py);
        }

        bool handle_pointer_press(double px, double py) override {
            auto alive = alive_;
            const bool hit = checkbox_.handle_pointer_press(px, py);
            (void)alive;
            return hit;
        }

        void handle_pointer_release() noexcept override {}

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& shader
        ) const override {
            checkbox_.draw(screen_w, screen_h, shader, font_atlas_.get());
        }

    private:
        std::string key_;
        std::string label_;
        nao::model::Rect bounds_{};
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        std::shared_ptr<bool> alive_;
        Checkbox checkbox_;
        std::function<void()> on_changed_;
    };

    class IconBoxSettingsWidget final : public ISettingsWidget {
    public:
        IconBoxSettingsWidget(
            std::string key,
            nao::model::Rect bounds,
            std::string icon_path,
            std::shared_ptr<nao::render::FontAtlas> font_atlas,
            std::function<void()> on_click
        )
            : key_(std::move(key)),
            label_("Icon"),
            bounds_(bounds),
            icon_path_(std::move(icon_path)),
            font_atlas_(std::move(font_atlas)),
            alive_(std::make_shared<bool>(true)),
            on_click_(std::move(on_click)) {}

        ~IconBoxSettingsWidget() override {
            if (alive_) {
                *alive_ = false;
            }
        }

        const std::string& key() const noexcept override { return key_; }
        const std::string& label() const noexcept override { return label_; }
        const nao::model::Rect& bounds() const noexcept override { return bounds_; }
        void set_bounds(nao::model::Rect b) noexcept override { bounds_ = b; }

        void set_on_any_changed(std::function<void()> cb) override { on_changed_ = std::move(cb); }

        const std::string& icon_path() const noexcept { return icon_path_; }
        void set_icon_path(std::string path) {
            icon_path_ = std::move(path);
            if (alive_ && *alive_ && on_changed_) {
                on_changed_();
            }
        }

        bool handle_pointer_move(double px, double py) noexcept override {
            hovered_ = bounds_.contains(px, py);
            return hovered_;
        }

        bool handle_pointer_press(double px, double py) override {
            if (!bounds_.contains(px, py)) {
                return false;
            }
            auto alive = alive_;
            auto click_cb = on_click_;
            if (click_cb) {
                click_cb();
            }
            if (alive && *alive && on_changed_) {
                on_changed_();
            }
            return true;
        }

        void handle_pointer_release() noexcept override {}

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& shader
        ) const override {
            if (bounds_.w <= 0 || bounds_.h <= 0 || !shader.valid()) {
                return;
            }

            const RgbaColor border = hovered_
                ? RgbaColor{0.55f, 0.72f, 0.96f, 0.95f}
                : RgbaColor{0.35f, 0.42f, 0.54f, 0.95f};
            const RgbaColor bg = hovered_
                ? RgbaColor{0.20f, 0.27f, 0.38f, 0.98f}
                : RgbaColor{0.12f, 0.15f, 0.21f, 0.98f};

            shader.draw_rect(screen_w, screen_h, bounds_.x, bounds_.y, bounds_.w, bounds_.h, border);
            shader.draw_rect(
                screen_w,
                screen_h,
                bounds_.x + 1,
                bounds_.y + 1,
                std::max(1, bounds_.w - 2),
                std::max(1, bounds_.h - 2),
                bg
            );

            if (font_atlas_ != nullptr && font_atlas_->valid()) {
                const std::string glyph = icon_path_.empty() ? "?" : "ICO";
                const float text_w = font_atlas_->measure_text_width(glyph);
                const float font_h = static_cast<float>(font_atlas_->pixel_height());
                const float tx = static_cast<float>(bounds_.x) +
                                (static_cast<float>(bounds_.w) - text_w) * 0.5f;
                const float ty = static_cast<float>(bounds_.y) +
                                (static_cast<float>(bounds_.h) - font_h) * 0.5f;
                font_atlas_->draw_text(
                    screen_w,
                    screen_h,
                    glyph,
                    tx,
                    ty,
                    RgbaColor{0.92f, 0.95f, 1.0f, 1.0f}
                );
            }
        }

    private:
        std::string key_;
        std::string label_;
        nao::model::Rect bounds_{};
        std::string icon_path_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        std::shared_ptr<bool> alive_;
        std::function<void()> on_click_;
        std::function<void()> on_changed_;
        bool hovered_ = false;
    };
} // namespace nao::shell