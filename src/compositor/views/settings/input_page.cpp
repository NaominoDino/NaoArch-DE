#include "compositor/views/settings/input_page.hpp"

namespace nao::shell {
    void InputPageBuilder::build(PageBuildContext& ctx, int& io_raw_y) const {
        append_setting_row(ctx, io_raw_y, "input.seat", "Seat", "seat0 (libinput)");
        append_setting_row(ctx, io_raw_y, "input.exit_key", "Exit Key", "Escape");
    }
} // namespace nao::shell