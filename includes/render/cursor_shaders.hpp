#pragma once
    namespace nao::render::shaders {

    inline constexpr const char* kCursorVertexShader = R"(
    attribute vec2 a_pos;

    void main() {
        gl_Position = vec4(a_pos, 0.0, 1.0);
    }
    )";

    inline constexpr const char* kCursorFragmentShader = R"(
    precision mediump float;
    uniform vec4 u_color;

    void main() {
        gl_FragColor = u_color;
    }
    )";
} // namespace nao::render::shaders