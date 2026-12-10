#include "compositor/views/settings/general_page.hpp"

namespace nao::shell {
    void GeneralPageBuilder::build(PageBuildContext& ctx, int& io_raw_y) const {
        append_setting_row(ctx, io_raw_y, "general.session", "Session Backend", "DRM/KMS + GLES2");
        append_setting_row(ctx, io_raw_y, "general.config_dir", "Config Source", "config/");
    }
} // namespace nao::shell