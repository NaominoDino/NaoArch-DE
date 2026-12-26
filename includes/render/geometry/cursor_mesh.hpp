// includes/render/geometry/cursor_mesh.hpp
#pragma once

#include <array>
#include <vector>

namespace nao::render::geometry {
    // Builds a pointer arrow polygon (tip at (ox, oy)) split into 4 triangles (12 vertices = 24 floats in NDC).
    std::array<float, 24> build_arrow_tris(
        float ox,
        float oy,
        float scale,
        int screen_w,
        int screen_h
    ) noexcept;

    // Builds horizontal double-arrow resize triangles centered near (ox, oy) (floats in NDC).
    std::vector<float> build_resize_h_tris(float ox, float oy, float scale, int screen_w, int screen_h);

    // Builds vertical double-arrow resize triangles centered near (ox, oy) (floats in NDC).
    std::vector<float> build_resize_v_tris(float ox, float oy, float scale, int screen_w, int screen_h);

    // Builds diagonal NW-SE (top-left / bottom-right) resize triangles (floats in NDC).
    std::vector<float> build_resize_nwse_tris(float ox, float oy, float scale, int screen_w, int screen_h);

    // Builds diagonal NE-SW (top-right / bottom-left) resize triangles (floats in NDC).
    std::vector<float> build_resize_nesw_tris(float ox, float oy, float scale, int screen_w, int screen_h);
} // namespace nao::render::geometry