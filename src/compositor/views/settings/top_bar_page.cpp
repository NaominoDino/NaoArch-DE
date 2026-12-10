#include "compositor/views/settings/top_bar_page.hpp"

namespace nao::shell {
    void TopBarPageBuilder::build(PageBuildContext& ctx, int& io_raw_y) const {
        TopBarConfig* cfg = &ctx.top_bar_cfg;
        const auto notify = ctx.notify_top_bar_changed;

        append_setting_slider(
            ctx,
            io_raw_y,
            "top_bar.transparency",
            "Transparency",
            0,
            100,
            cfg->transparency,
            5,
            "%",
            [cfg, notify](int val) {
                cfg->transparency = val;
                if (notify) {
                    notify();
                }
            }
        );
    }
} // namespace nao::shell