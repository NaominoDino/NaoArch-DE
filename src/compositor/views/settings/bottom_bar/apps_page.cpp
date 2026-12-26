// src/compositor/views/settings/bottom_bar/apps_page.cpp
#include "compositor/views/settings/bottom_bar/apps_page.hpp"
#include "compositor/views/settings/bottom_bar/app_widgets.hpp"
#include "compositor/views/settings/settings_common.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nao::shell {
    namespace {

    class ActionButtonSettingsWidget final : public ISettingsWidget {
    public:
        ActionButtonSettingsWidget(
            std::string key,
            nao::model::Rect bounds,
            std::string text,
            std::shared_ptr<nao::render::FontAtlas> font_atlas,
            std::function<void()> on_click
        )
            : key_(std::move(key)),
            label_(text),
            bounds_(bounds),
            text_(std::move(text)),
            font_atlas_(std::move(font_atlas)),
            on_click_(std::move(on_click)) {}

        const std::string& key() const noexcept override { return key_; }
        const std::string& label() const noexcept override { return label_; }
        const nao::model::Rect& bounds() const noexcept override { return bounds_; }
        void set_bounds(nao::model::Rect b) noexcept override { bounds_ = b; }

        void set_on_any_changed(std::function<void()> cb) override {
            on_changed_ = std::move(cb);
        }

        bool handle_pointer_move(double px, double py) noexcept override {
            hovered_ = bounds_.contains(px, py);
            return hovered_;
        }

        bool handle_pointer_press(double px, double py) override {
            if (!bounds_.contains(px, py)) {
                return false;
            }
            auto click_cb = on_click_;
            auto changed_cb = on_changed_;
            if (click_cb) {
                click_cb();
            }
            if (changed_cb) {
                changed_cb();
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

            if (font_atlas_ != nullptr && font_atlas_->valid() && !text_.empty()) {
                const float text_w = font_atlas_->measure_text_width(text_);
                const float font_h = static_cast<float>(font_atlas_->pixel_height());
                const float tx = static_cast<float>(bounds_.x) +
                                (static_cast<float>(bounds_.w) - text_w) * 0.5f;
                const float ty = static_cast<float>(bounds_.y) +
                                (static_cast<float>(bounds_.h) - font_h) * 0.5f;
                font_atlas_->draw_text(
                    screen_w,
                    screen_h,
                    text_,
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
        std::string text_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        std::function<void()> on_click_;
        std::function<void()> on_changed_;
        bool hovered_ = false;
    };

    std::string make_unique_app_id(const std::vector<AppEntryConfig>& entries) {
        std::size_t n = 1;
        while (true) {
            const std::string candidate = "app_" + std::to_string(n);
            const bool exists = std::any_of(
                entries.begin(),
                entries.end(),
                [&](const AppEntryConfig& e) { return e.id == candidate; }
            );
            if (!exists) {
                return candidate;
            }
            ++n;
        }
    }

    } // namespace

    void AppsPageBuilder::build(PageBuildContext& ctx, int& io_raw_y) const {
        const int x = ctx.pane_rect.x;
        const int w = ctx.pane_rect.w;

        // Capture member pointers/copies, NEVER [&ctx] (ctx is a local in rebuild_layout()).
        auto* entries_ptr = &ctx.app_entries;
        auto notify_apps_changed = ctx.notify_apps_changed;
        auto open_icon_picker = ctx.open_icon_picker;

        if (ctx.app_entries.empty()) {
            nao::model::Rect empty_rect{x, io_raw_y, w, ctx.row_height};
            ctx.rows.push_back(RowEntry{
                "apps.empty",
                "No applications configured",
                "Click + to add an app",
                empty_rect
            });
            io_raw_y += ctx.row_height + ctx.row_gap;
        } else {
            constexpr int kLabelW = 140;
            constexpr int kIconBoxW = 36;
            constexpr int kCheckboxW = 108;
            constexpr int kBtnSize = 28;
            constexpr int kGap = 10;

            const int entry_h = std::max(ctx.row_height, 52);
            const int icon_x = x + kLabelW + kGap;
            const int input_x = icon_x + kIconBoxW + kGap;
            const int input_w = std::max(100, w - kLabelW - kIconBoxW - kCheckboxW - kBtnSize - kGap * 5);
            const int checkbox_x = input_x + input_w + kGap;
            const int remove_x = checkbox_x + kCheckboxW + kGap;

            for (std::size_t i = 0; i < ctx.app_entries.size(); ++i) {
                const auto& app = ctx.app_entries[i];
                const std::string app_id = app.id;

                // Keep RowEntry strictly in the left label column so it does not cover IconBox/InputBox/Checkbox.
                nao::model::Rect label_rect{x, io_raw_y, kLabelW, entry_h};
                ctx.rows.push_back(RowEntry{
                    "apps." + app_id,
                    app.label,
                    {},
                    label_rect
                });

                const int control_h = std::max(28, entry_h - 16);
                const int control_y = io_raw_y + (entry_h - control_h) / 2;
                const nao::model::Rect icon_rect{icon_x, control_y, kIconBoxW, control_h};

                auto icon_widget = std::make_unique<IconBoxSettingsWidget>(
                    "apps." + app_id + ".icon",
                    icon_rect,
                    app.icon,
                    ctx.font_atlas,
                    [open_icon_picker, app_id, icon_rect]() {
                        if (open_icon_picker) {
                            open_icon_picker(app_id, icon_rect);
                        }
                    }
                );
                ctx.widgets.push_back(std::move(icon_widget));

                auto input_widget = std::make_unique<InputBoxSettingsWidget>(
                    "apps." + app_id + ".exec",
                    nao::model::Rect{input_x, control_y, input_w, control_h},
                    "exec ",
                    app.exec,
                    ctx.font_atlas,
                    [entries_ptr, app_id, notify_apps_changed](const std::string& next_exec) {
                        auto it = std::find_if(
                            entries_ptr->begin(),
                            entries_ptr->end(),
                            [&](const AppEntryConfig& e) { return e.id == app_id; }
                        );
                        if (it == entries_ptr->end()) {
                            return;
                        }
                        it->exec = next_exec;
                        if (notify_apps_changed) {
                            notify_apps_changed();
                        }
                    }
                );
                ctx.widgets.push_back(std::move(input_widget));

                auto exec_checkbox = std::make_unique<CheckboxSettingsWidget>(
                    "apps." + app_id + ".execution",
                    nao::model::Rect{checkbox_x, io_raw_y + (entry_h - 22) / 2, 22, 22},
                    "Execution",
                    app.execution,
                    ctx.font_atlas,
                    [entries_ptr, app_id, notify_apps_changed](bool enabled) {
                        auto it = std::find_if(
                            entries_ptr->begin(),
                            entries_ptr->end(),
                            [&](const AppEntryConfig& e) { return e.id == app_id; }
                        );
                        if (it == entries_ptr->end()) {
                            return;
                        }
                        it->execution = enabled;
                        if (notify_apps_changed) {
                            notify_apps_changed();
                        }
                    }
                );
                ctx.widgets.push_back(std::move(exec_checkbox));

                auto remove_btn = std::make_unique<ActionButtonSettingsWidget>(
                    "apps." + app_id + ".remove",
                    nao::model::Rect{remove_x, io_raw_y + (entry_h - kBtnSize) / 2, kBtnSize, kBtnSize},
                    "-",
                    ctx.font_atlas,
                    [entries_ptr, app_id, notify_apps_changed]() {
                        auto it = std::find_if(
                            entries_ptr->begin(),
                            entries_ptr->end(),
                            [&](const AppEntryConfig& e) { return e.id == app_id; }
                        );
                        if (it == entries_ptr->end()) {
                            return;
                        }
                        entries_ptr->erase(it);
                        if (notify_apps_changed) {
                            notify_apps_changed();
                        }
                    }
                );
                ctx.widgets.push_back(std::move(remove_btn));

                io_raw_y += entry_h + ctx.row_gap;
            }
        }

        // Bottom '+' row to add a new app
        constexpr int kAddBtnW = 36;
        constexpr int kAddBtnH = 28;
        const int add_row_h = std::max(40, ctx.row_height - 4);
        ctx.rows.push_back(RowEntry{
            "apps.add_row",
            "Add Application",
            {},
            nao::model::Rect{x, io_raw_y, w - kAddBtnW - 10, add_row_h}
        });

        auto add_btn = std::make_unique<ActionButtonSettingsWidget>(
            "apps.add",
            nao::model::Rect{x + w - kAddBtnW, io_raw_y + (add_row_h - kAddBtnH) / 2, kAddBtnW, kAddBtnH},
            "+",
            ctx.font_atlas,
            [entries_ptr, notify_apps_changed]() {
                const std::string new_id = make_unique_app_id(*entries_ptr);
                entries_ptr->push_back(AppEntryConfig{
                    new_id,
                    "New App",
                    "",
                    "",
                    true
                });
                if (notify_apps_changed) {
                    notify_apps_changed();
                }
            }
        );
        ctx.widgets.push_back(std::move(add_btn));

        io_raw_y += add_row_h + ctx.row_gap;
    }
} // namespace nao::shell