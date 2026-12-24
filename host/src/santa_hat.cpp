// Photo Mode's Santa hat: a model of our own, made here in the game's vertex and display list format.
//
// The game has no such hat, so its army helmet is worn (photo_mode.cpp), which puts a model on Conker's head that
// follows every pose, and as the helmet is drawn its display list is swapped for this one. The helmet's second
// matrix is the head's: x across, y up, z out of the face; the helmet reaches 48 to the sides and 36 up.
//
// The list and its vertices are put in memory past the console's 8 MB, which the game never touches (the graphics
// can reach 16 MB).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "recomp.h"
#include "conker.hpp"

namespace {
    constexpr uint32_t memory_start = 0x80E00000;
    uint32_t worn = 0;
    constexpr int texture_size = 32;
    constexpr float pi = 3.14159265f;

    struct V3 { float x, y, z; };
    V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    V3 cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    V3 unit(V3 a) { return a * (1.0f / std::max(std::sqrt(dot(a, a)), 1e-6f)); }

    struct Vertex { V3 at, normal; float s, t; }; // s and t in texture pixels

    // A fixed scatter of values from 0 to 1.
    float noise(uint32_t x, uint32_t y) {
        uint32_t h = x * 374761393u + y * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float)((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
    }

    struct Writer {
        uint8_t* rdram;
        uint32_t data = memory_start + 0x1000; // the list itself comes first
        std::vector<std::array<uint32_t, 2>> list;

        void word(uint32_t at, uint32_t value) { MEM_W(0, (gpr)(int32_t)at) = (int32_t)value; }
        void put(uint32_t a, uint32_t b) { list.push_back({ a, b }); }
        uint32_t room(uint32_t bytes) { const uint32_t at = data; data += (bytes + 15) & ~15u; return at; }

        // A grid of vertices, `across` to a row, drawn a pair of rows at a time (the vertex buffer holds 32).
        void grid(const std::vector<Vertex>& v, int across) {
            const int rows = (int)v.size() / across;
            for (int row = 0; row + 1 < rows; row++) {
                const int count = across * 2;
                const uint32_t vertices = room(count * 16), normals = room(count * 2);
                for (int i = 0; i < count; i++) {
                    const Vertex& p = v[row * across + i];
                    const uint32_t at = vertices + i * 16;
                    const V3 n = unit(p.normal) * 120.0f;
                    auto half = [](float f) { return (uint32_t)(uint16_t)(int16_t)std::lround(f); };
                    word(at, half(p.at.x) << 16 | half(p.at.y));
                    word(at + 4, half(p.at.z) << 16 | (uint8_t)(int8_t)std::lround(n.z)); // this game's normals: z here,
                    word(at + 8, half(p.s * 32.0f) << 16 | half(p.t * 32.0f));
                    word(at + 12, 0xE0E0E0FF);
                    MEM_B(0, (gpr)(int32_t)(normals + i * 2)) = (int8_t)std::lround(n.x);     // x and y in a table
                    MEM_B(0, (gpr)(int32_t)(normals + i * 2 + 1)) = (int8_t)std::lround(n.y);
                }
                put(0xDC38000E, normals);
                put(0x01000000 | count << 12 | count << 1, vertices);
                for (int i = 0; i + 1 < across; i++) {
                    const int a = i, b = i + 1, c = across + i, d = c + 1;
                    put(0x06000000 | triangle(v, row * across, a, b, c), triangle(v, row * across, b, d, c));
                }
            }
        }

        // A triangle's corners in the order that faces it outwards.
        static uint32_t triangle(const std::vector<Vertex>& v, int first, int a, int b, int c) {
            const Vertex &p = v[first + a], &q = v[first + b], &r = v[first + c];
            if (dot(cross(q.at - p.at, r.at - p.at), p.normal + q.normal + r.normal) < 0.0f) std::swap(b, c);
            return (uint32_t)(a * 2) << 16 | (uint32_t)(b * 2) << 8 | (uint32_t)(c * 2);
        }

        void texture(uint32_t at) {
            put(0xE7000000, 0);
            put(0xFD100000, at);
            put(0xF5100000, 0x07000000);
            put(0xE6000000, 0);
            put(0xF3000000, 0x073FF100);
            put(0xE7000000, 0);
            put(0xF5101000, 0x00014050);
            put(0xF2000000, 0x0007C07C);
        }

        // A picture of colours lighter and darker by shade(x, y).
        template <typename Shade> uint32_t picture(float r, float g, float b, Shade shade) {
            const uint32_t at = room(texture_size * texture_size * 2);
            for (int y = 0; y < texture_size; y++) for (int x = 0; x < texture_size; x++) {
                const float light = shade(x, y);
                auto part = [&](float c) { return (uint32_t)std::clamp(std::lround(c * light * 31.0f), 0l, 31l); };
                MEM_H(0, (gpr)(int32_t)(at + (y * texture_size + x) * 2)) =
                    (int16_t)(part(r) << 11 | part(g) << 6 | part(b) << 1 | 1);
            }
            return at;
        }
    };

    // A tube along a line of points: rings around it, each its own size.
    struct Ring { V3 middle; float size; };
    std::vector<Vertex> tube(const std::vector<Ring>& rings, int across, float s_repeats, float t_scale, V3 side) {
        std::vector<Vertex> out;
        float along = 0.0f;
        for (size_t i = 0; i < rings.size(); i++) {
            const V3 way = unit(rings[std::min(i + 1, rings.size() - 1)].middle - rings[i ? i - 1 : 0].middle);
            side = unit(side - way * dot(side, way));
            const V3 other = cross(way, side);
            const float slope = i + 1 < rings.size() ? rings[i].size - rings[i + 1].size : 1.0f;
            if (i) { const V3 step = rings[i].middle - rings[i - 1].middle; along += std::sqrt(dot(step, step)); }
            for (int k = 0; k < across; k++) {
                const float turn = 2.0f * pi * k / (across - 1);
                const V3 out_way = side * std::cos(turn) + other * std::sin(turn);
                out.push_back({ rings[i].middle + out_way * rings[i].size, out_way + way * std::clamp(slope * 0.06f, -0.6f, 0.6f),
                    s_repeats * texture_size * k / (across - 1), along * t_scale });
            }
        }
        return out;
    }

    void build(uint8_t* rdram) {
        Writer w{ rdram };
        const uint32_t cloth = w.picture(0.86f, 0.05f, 0.07f, [](int x, int y) {
            return 0.86f + 0.10f * noise(x, y) + (((x + y) & 3) == 0 ? -0.07f : 0.03f); // a fine twill
        });
        const uint32_t fur = w.picture(1.0f, 1.0f, 1.0f, [](int x, int y) {
            // Tufts: soft blobs, with single hairs over them.
            float blob = 0.0f;
            for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) blob += noise((((x + i * 3) & 31) / 4) + 50, (((y + j * 3) & 31) / 4) + 90);
            return 0.76f + 0.16f * blob / 4.0f + 0.12f * noise(x + 7, y / 2 + 31);
        });

        w.put(0xE7000000, 0);
        w.put(0xFC000000 | 1u << 20 | 4u << 15 | 7u << 12 | 7u << 9 | 15u << 5 | 31u,             // the picture times the
            15u << 28 | 15u << 24 | 7u << 21 | 7u << 18 | 7u << 15 | 7u << 12 | 6u << 9 | 0u << 6 | 7u << 3 | 0u); // light, then as it is
        w.put(0xD7000002, 0xFFFFFFFF);
        w.put(0xDE000000, 0x08000000); // the game's own drawing mode for solid models, its pictures in plain colours

        // The cloth: up off the head, then over to one side and down behind.
        const std::vector<Ring> cone = { { { 0, 4, 0 }, 34 }, { { 0, 15, -1 }, 32.5f }, { { 1, 27, -3 }, 28 }, { { 4, 38, -6 }, 23 },
            { { 11, 47, -9 }, 18.5f }, { { 22, 52, -12 }, 15 }, { { 34, 50, -14 }, 12 }, { { 43, 42, -15 }, 9.5f },
            { { 48, 31, -15 }, 7.5f }, { { 50, 20, -15 }, 5.5f } };
        w.texture(cloth);
        w.grid(tube(cone, 14, 4.0f, 0.9f, { 1, 0, 0 }), 14);

        // The fur trim around the head, a little higher at the front, and the bobble.
        w.texture(fur);
        constexpr int around = 18, thick = 9;
        std::vector<Vertex> trim;
        for (int j = 0; j < around; j++) {
            const float turn = 2.0f * pi * j / (around - 1);
            const V3 out_way = { std::sin(turn), 0, std::cos(turn) };
            const V3 middle = { out_way.x * 34, 5 + out_way.z * 5, out_way.z * 34 };
            const float fat = 1.0f + 0.16f * (noise(j % (around - 1), 5) - 0.5f);
            for (int k = 0; k < thick; k++) {
                const float roll = 2.0f * pi * k / (thick - 1);
                const V3 way = out_way * std::cos(roll) + V3{ 0, 1, 0 } * std::sin(roll);
                trim.push_back({ middle + out_way * (std::cos(roll) * 7.5f * fat) + V3{ 0, std::sin(roll) * 9.0f * fat, 0 }, way,
                    64.0f * k / (thick - 1), 224.0f * j / (around - 1) });
            }
        }
        w.grid(trim, thick);
        std::vector<Vertex> bobble;
        for (int j = 0; j < 8; j++) {
            const float down = pi * j / 7;
            for (int k = 0; k < 11; k++) {
                const float turn = 2.0f * pi * k / 10;
                const V3 way = { std::sin(down) * std::cos(turn), std::cos(down), std::sin(down) * std::sin(turn) };
                const float size = 12.0f + (j == 0 || j == 7 ? 0.0f : 2.0f * (noise(k % 10, j + 40) - 0.5f));
                bobble.push_back({ V3{ 51, 9, -15 } + way * size, way, 64.0f * k / 10, 40.0f * j / 7 });
            }
        }
        w.grid(bobble, 11);
        w.put(0xE7000000, 0);
        w.put(0xDF000000, 0);
        for (size_t i = 0; i < w.list.size(); i++) {
            w.word(memory_start + (uint32_t)i * 8, w.list[i][0]);
            w.word(memory_start + (uint32_t)i * 8 + 4, w.list[i][1]);
        }
        // For Photo Mode, which swaps it for the army helmet: on the helmet's own place on the head.
        worn = w.room(16);
        w.word(worn, 0xDA380003); w.word(worn + 4, 0x03000040);
        w.word(worn + 8, 0xDE010000); w.word(worn + 12, memory_start);
    }
}

uint32_t conker::santa_hat(uint8_t* rdram, bool as_helmet) {
    static bool built = false;
    if (!built) {
        build(rdram);
        built = true;
    }
    return as_helmet ? worn : memory_start;
}
