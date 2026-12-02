#pragma once

namespace nao::shell::shaders {
    inline constexpr const char* kTopBarRectVertexShader = R"(
    attribute vec2 a_pos;

    void main() {
        gl_Position = vec4(a_pos, 0.0, 1.0);
    }
    )";

    inline constexpr const char* kTopBarRectFragmentShader = R"(
    precision mediump float;
    uniform vec4 u_color;

    void main() {
        gl_FragColor = u_color;
    }
    )";

    inline constexpr const char* kTopBarTextVertexShader = R"(
    attribute vec2 a_pos;
    attribute vec2 a_uv;
    varying vec2 v_uv;

    void main() {
        v_uv = a_uv;
        gl_Position = vec4(a_pos, 0.0, 1.0);
    }
    )";

    inline constexpr const char* kTopBarTextFragmentShader = R"(
    precision mediump float;
    uniform sampler2D u_tex;
    uniform vec4 u_color;
    varying vec2 v_uv;

    void main() {
        float alpha = texture2D(u_tex, v_uv).a;
        gl_FragColor = vec4(u_color.rgb, u_color.a * alpha);
    }
    )";
} // namespace nao::shell::shaders