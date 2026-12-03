#pragma once

namespace nao::render::shaders {
    inline constexpr const char* kBackgroundVertexShader = R"(
    attribute vec2 a_pos;
    attribute vec2 a_uv;
    varying vec2 v_uv;

    void main() {
        v_uv = a_uv;
        gl_Position = vec4(a_pos, 0.0, 1.0);
    }
    )";

    inline constexpr const char* kBackgroundFragmentShader = R"(
    precision mediump float;
    uniform sampler2D u_tex;
    varying vec2 v_uv;

    void main() {
        gl_FragColor = texture2D(u_tex, v_uv);
    }
    )";
} // namespace nao::render::shaders