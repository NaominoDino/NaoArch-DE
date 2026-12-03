#pragma once

#include <array>

namespace nao::render::geometry {
    // Builds a pointer arrow polygon (tip at (ox, oy)) split into 4 triangles (12 vertices = 24 floats in NDC).
    std::array<float, 24> build_arrow_tris(
        float ox,
        float oy,
        float scale,
        int screen_w,
        int screen_h
    ) noexcept;
} // namespace nao::render::geometry