#pragma once

namespace nao::shell::shaders {
    inline constexpr const char* kRectVertexShader = R"(
    attribute vec2 a_pos;

    void main() {
        gl_Position = vec4(a_pos, 0.0, 1.0);
    }
    )";

    inline constexpr const char* kRectFragmentShader = R"(
    precision mediump float;
    uniform vec4 u_color;

    void main() {
        gl_FragColor = u_color;
    }
    )";

    inline constexpr const char* kIconVertexShader = R"(
    attribute vec2 a_pos;
    attribute vec2 a_uv;
    varying vec2 v_uv;

    void main() {
        v_uv = a_uv;
        gl_Position = vec4(a_pos, 0.0, 1.0);
    }
    )";

    inline constexpr const char* kIconFragmentShader = R"(
    precision mediump float;
    uniform sampler2D u_tex;
    varying vec2 v_uv;

    void main() {
        gl_FragColor = texture2D(u_tex, v_uv);
    }
    )";
} // namespace nao::shell::shaders