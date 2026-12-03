#include "render/geometry/cursor_mesh.hpp"
#include "render/gl_program.hpp"

namespace nao::render::geometry {
    std::array<float, 24> build_arrow_tris(
        float ox,
        float oy,
        float scale,
        int screen_w,
        int screen_h
    ) noexcept {
        const float pts[7][2] = {
            {ox + 0.0f * scale,  oy + 0.0f * scale},
            {ox + 0.0f * scale,  oy + 18.0f * scale},
            {ox + 5.0f * scale,  oy + 14.0f * scale},
            {ox + 9.0f * scale,  oy + 22.0f * scale},
            {ox + 12.0f * scale, oy + 20.0f * scale},
            {ox + 8.0f * scale,  oy + 12.0f * scale},
            {ox + 13.0f * scale, oy + 12.0f * scale},
        };

        const int tri_idx[12] = {
            0, 1, 2,
            0, 2, 6,
            2, 3, 4,
            2, 4, 5,
        };

        std::array<float, 24> out{};
        for (int i = 0; i < 12; ++i) {
            const int idx = tri_idx[i];
            out[static_cast<size_t>(i * 2 + 0)] = gl::to_ndc_x(pts[idx][0], screen_w);
            out[static_cast<size_t>(i * 2 + 1)] = gl::to_ndc_y(pts[idx][1], screen_h);
        }
        return out;
    }
} // namespace nao::render::geometry