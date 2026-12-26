// src/render/geometry/cursor_mesh.cpp
#include "render/geometry/cursor_mesh.hpp"
#include "render/gl_program.hpp"

#include <cmath>

namespace nao::render::geometry {
    namespace {
        void push_rect_ndc(
            std::vector<float>& out,
            float x,
            float y,
            float w,
            float h,
            int screen_w,
            int screen_h
        ) {
            const float x0 = gl::to_ndc_x(x, screen_w);
            const float y0 = gl::to_ndc_y(y, screen_h);
            const float x1 = gl::to_ndc_x(x + w, screen_w);
            const float y1 = gl::to_ndc_y(y + h, screen_h);
            const float quad[12] = {
                x0, y0, x1, y0, x1, y1,
                x0, y0, x1, y1, x0, y1,
            };
            out.insert(out.end(), quad, quad + 12);
        }

        void push_tri_ndc(
            std::vector<float>& out,
            float ax, float ay,
            float bx, float by,
            float cx, float cy,
            int screen_w,
            int screen_h
        ) {
            const float tri[6] = {
                gl::to_ndc_x(ax, screen_w), gl::to_ndc_y(ay, screen_h),
                gl::to_ndc_x(bx, screen_w), gl::to_ndc_y(by, screen_h),
                gl::to_ndc_x(cx, screen_w), gl::to_ndc_y(cy, screen_h),
            };
            out.insert(out.end(), tri, tri + 6);
        }
    } // namespace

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

    std::vector<float> build_resize_h_tris(float ox, float oy, float scale, int screen_w, int screen_h) {
        std::vector<float> out;
        out.reserve(48);
        const float shaft_w = 14.0f * scale;
        const float shaft_h = 3.0f * scale;
        const float head = 6.0f * scale;

        push_rect_ndc(out, ox - shaft_w * 0.5f, oy - shaft_h * 0.5f, shaft_w, shaft_h, screen_w, screen_h);
        push_tri_ndc(
            out,
            ox - shaft_w * 0.5f - head, oy,
            ox - shaft_w * 0.5f, oy - head,
            ox - shaft_w * 0.5f, oy + head,
            screen_w, screen_h
        );
        push_tri_ndc(
            out,
            ox + shaft_w * 0.5f + head, oy,
            ox + shaft_w * 0.5f, oy - head,
            ox + shaft_w * 0.5f, oy + head,
            screen_w, screen_h
        );
        return out;
    }

    std::vector<float> build_resize_v_tris(float ox, float oy, float scale, int screen_w, int screen_h) {
        std::vector<float> out;
        out.reserve(48);
        const float shaft_w = 3.0f * scale;
        const float shaft_h = 14.0f * scale;
        const float head = 6.0f * scale;

        push_rect_ndc(out, ox - shaft_w * 0.5f, oy - shaft_h * 0.5f, shaft_w, shaft_h, screen_w, screen_h);
        push_tri_ndc(
            out,
            ox, oy - shaft_h * 0.5f - head,
            ox - head, oy - shaft_h * 0.5f,
            ox + head, oy - shaft_h * 0.5f,
            screen_w, screen_h
        );
        push_tri_ndc(
            out,
            ox, oy + shaft_h * 0.5f + head,
            ox - head, oy + shaft_h * 0.5f,
            ox + head, oy + shaft_h * 0.5f,
            screen_w, screen_h
        );
        return out;
    }

    std::vector<float> build_resize_nwse_tris(float ox, float oy, float scale, int screen_w, int screen_h) {
        std::vector<float> out;
        out.reserve(60);
        const float d = 9.0f * scale;
        const float t = 2.0f * scale;
        const float h = 5.5f * scale;

        // Diagonal bar from (ox - d, oy - d) to (ox + d, oy + d)
        push_tri_ndc(out, ox - d - t, oy - d + t, ox - d + t, oy - d - t, ox + d + t, oy + d - t, screen_w, screen_h);
        push_tri_ndc(out, ox - d - t, oy - d + t, ox + d + t, oy + d - t, ox + d - t, oy + d + t, screen_w, screen_h);

        // NW arrowhead
        push_tri_ndc(out, ox - d - h, oy - d - h, ox - d + h, oy - d, ox - d, oy - d + h, screen_w, screen_h);
        // SE arrowhead
        push_tri_ndc(out, ox + d + h, oy + d + h, ox + d - h, oy + d, ox + d, oy + d - h, screen_w, screen_h);
        return out;
    }

    std::vector<float> build_resize_nesw_tris(float ox, float oy, float scale, int screen_w, int screen_h) {
        std::vector<float> out;
        out.reserve(60);
        const float d = 9.0f * scale;
        const float t = 2.0f * scale;
        const float h = 5.5f * scale;

        // Diagonal bar from (ox - d, oy + d) to (ox + d, oy - d)
        push_tri_ndc(out, ox - d - t, oy + d - t, ox - d + t, oy + d + t, ox + d + t, oy - d + t, screen_w, screen_h);
        push_tri_ndc(out, ox - d - t, oy + d - t, ox + d + t, oy - d + t, ox + d - t, oy - d - t, screen_w, screen_h);

        // NE arrowhead
        push_tri_ndc(out, ox + d + h, oy - d - h, ox + d - h, oy - d, ox + d, oy - d + h, screen_w, screen_h);
        // SW arrowhead
        push_tri_ndc(out, ox - d - h, oy + d + h, ox - d + h, oy + d, ox - d, oy + d - h, screen_w, screen_h);
        return out;
    }
} // namespace nao::render::geometry