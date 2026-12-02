#pragma once

#include <array>
#include <cstdint>

namespace nao::shell::glyphs {
    inline constexpr int kGlyphW = 5;
    inline constexpr int kGlyphH = 7;
    inline constexpr int kFirstAscii = 32;
    inline constexpr int kLastAscii = 126;
    inline constexpr int kGlyphCount = kLastAscii - kFirstAscii + 1;

    inline const std::array<uint8_t, 7>& glyph_rows(char ch) noexcept {
        static const std::array<uint8_t, 7> space  = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
        static const std::array<uint8_t, 7> colon  = {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00};
        static const std::array<uint8_t, 7> dash   = {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00};
        static const std::array<uint8_t, 7> dot    = {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C};
        static const std::array<uint8_t, 7> slash  = {0x01, 0x02, 0x04, 0x08, 0x10, 0x00, 0x00};
        static const std::array<uint8_t, 7> pct    = {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03};
        static const std::array<uint8_t, 7> lparen = {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02};
        static const std::array<uint8_t, 7> rparen = {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08};

        static const std::array<uint8_t, 7> d0 = {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E};
        static const std::array<uint8_t, 7> d1 = {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E};
        static const std::array<uint8_t, 7> d2 = {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F};
        static const std::array<uint8_t, 7> d3 = {0x1F, 0x02, 0x04, 0x06, 0x01, 0x11, 0x0E};
        static const std::array<uint8_t, 7> d4 = {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02};
        static const std::array<uint8_t, 7> d5 = {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E};
        static const std::array<uint8_t, 7> d6 = {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E};
        static const std::array<uint8_t, 7> d7 = {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08};
        static const std::array<uint8_t, 7> d8 = {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E};
        static const std::array<uint8_t, 7> d9 = {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C};

        static const std::array<uint8_t, 7> A = {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
        static const std::array<uint8_t, 7> B = {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E};
        static const std::array<uint8_t, 7> C = {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E};
        static const std::array<uint8_t, 7> D = {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E};
        static const std::array<uint8_t, 7> E = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F};
        static const std::array<uint8_t, 7> F = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10};
        static const std::array<uint8_t, 7> G = {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F};
        static const std::array<uint8_t, 7> H = {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
        static const std::array<uint8_t, 7> I = {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E};
        static const std::array<uint8_t, 7> J = {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C};
        static const std::array<uint8_t, 7> K = {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11};
        static const std::array<uint8_t, 7> L = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F};
        static const std::array<uint8_t, 7> M = {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11};
        static const std::array<uint8_t, 7> N = {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11};
        static const std::array<uint8_t, 7> O = {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
        static const std::array<uint8_t, 7> P = {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10};
        static const std::array<uint8_t, 7> Q = {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D};
        static const std::array<uint8_t, 7> R = {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11};
        static const std::array<uint8_t, 7> S = {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E};
        static const std::array<uint8_t, 7> T = {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04};
        static const std::array<uint8_t, 7> U = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
        static const std::array<uint8_t, 7> V = {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04};
        static const std::array<uint8_t, 7> W = {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11};
        static const std::array<uint8_t, 7> X = {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11};
        static const std::array<uint8_t, 7> Y = {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04};
        static const std::array<uint8_t, 7> Z = {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F};

        switch (ch) {
            case ' ': return space;
            case ':': return colon;
            case '-': return dash;
            case '.': return dot;
            case '/': return slash;
            case '%': return pct;
            case '(': return lparen;
            case ')': return rparen;
            case '0': return d0;
            case '1': return d1;
            case '2': return d2;
            case '3': return d3;
            case '4': return d4;
            case '5': return d5;
            case '6': return d6;
            case '7': return d7;
            case '8': return d8;
            case '9': return d9;
            case 'A': case 'a': return A;
            case 'B': case 'b': return B;
            case 'C': case 'c': return C;
            case 'D': case 'd': return D;
            case 'E': case 'e': return E;
            case 'F': case 'f': return F;
            case 'G': case 'g': return G;
            case 'H': case 'h': return H;
            case 'I': case 'i': return I;
            case 'J': case 'j': return J;
            case 'K': case 'k': return K;
            case 'L': case 'l': return L;
            case 'M': case 'm': return M;
            case 'N': case 'n': return N;
            case 'O': case 'o': return O;
            case 'P': case 'p': return P;
            case 'Q': case 'q': return Q;
            case 'R': case 'r': return R;
            case 'S': case 's': return S;
            case 'T': case 't': return T;
            case 'U': case 'u': return U;
            case 'V': case 'v': return V;
            case 'W': case 'w': return W;
            case 'X': case 'x': return X;
            case 'Y': case 'y': return Y;
            case 'Z': case 'z': return Z;
            default: return space;
        }
    }
} // namespace nao::shell::glyphs