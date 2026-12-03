#pragma once

namespace nao::render::shaders {
    inline constexpr const char* kTextVertexShader = R"(
        attribute vec2 a_pos;
        attribute vec2 a_uv;
        varying vec2 v_uv;
        void main() {
            v_uv = a_uv;
            gl_Position = vec4(a_pos, 0.0, 1.0);
        }
    )";

    inline constexpr const char* kTextFragmentShader = R"(
        precision mediump float;
        varying vec2 v_uv;
        uniform sampler2D u_tex;
        uniform vec4 u_color;
        void main() {
            float alpha = texture2D(u_tex, v_uv).a;
            gl_FragColor = vec4(u_color.rgb, u_color.a * alpha);
        }
    )";
} // namespace nao::render::shaders