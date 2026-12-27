// Christmas: from December 18 to January 3 (or as the Christmas setting says) there's snow on the opening's Rareware sign, Conker and
// the characters of the bar have Santa hats, the bar is decorated, and there's snow on the menus' words. The opening always plays then.
//
// The models are ours (assets/christmas.bin, made by tools/christmas/models.py), written in the game's own formats past the console's
// 8 MB, as the Santa hat is (santa_hat.cpp). Only what is drawn changes: nothing in how the game plays.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <map>
#include <vector>

#include "recomp.h"
#include "conker.hpp"
#include "recompui/recompui.h"
#include "util/file.h"

namespace {
    constexpr uint32_t opening = 0x21, bar = 0x1D; // rooms (0x800BE9F0)
    constexpr uint32_t objects = 0x800CC2D0, object_size = 0x32C;
    constexpr uint32_t memory = 0x80900000, memory_end = 0x80E00000; // (the hat is after it)
    std::atomic<uint32_t> choice{ 0 }; // the setting: by date, always, never

    uint32_t get(uint8_t* rdram, uint32_t at) { return (uint32_t)MEM_W(0, (gpr)(int32_t)at); }
    void word(uint8_t* rdram, uint32_t at, uint32_t v) { MEM_W(0, (gpr)(int32_t)at) = (int32_t)v; }
    uint32_t room(uint8_t* rdram) { return get(rdram, 0x800BE9F0); }
    double room_seconds(uint8_t* rdram) { return (int32_t)get(rdram, 0x800E0A90) / 60.0; }

    uint32_t data = memory;
    bool fits(uint32_t bytes) { return data + bytes + 16 <= memory_end; }
    uint32_t take(uint32_t bytes) { const uint32_t at = data; data += (bytes + 15) & ~15u; return at; }

    // A matrix: turned about x and z (degrees), scaled and moved.
    void matrix(uint8_t* rdram, uint32_t at, float scale, float x, float y, float z, float about_x = 0.0f, float about_z = 0.0f) {
        const float a = about_x * 3.14159265f / 180.0f, b = about_z * 3.14159265f / 180.0f, ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b);
        const float m[4][4] = { { scale * cb, scale * sb * ca, scale * sb * sa, 0 }, { -scale * sb, scale * cb * ca, scale * cb * sa, 0 },
            { 0, -scale * sa, scale * ca, 0 }, { x, y, z, 1 } };
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
            const int32_t v = (int32_t)std::lround(m[i][j] * 65536.0f);
            MEM_H(i * 8 + j * 2, (gpr)(int32_t)at) = (int16_t)(v >> 16);
            MEM_H(32 + i * 8 + j * 2, (gpr)(int32_t)at) = (int16_t)v;
        }
    }

    // The game's own drawing mode for solid models without a texture. Its models reach it through segment 8, which is only sure to point
    // there while one of its characters is drawn: ours are also drawn before any, so they go straight to it.
    constexpr uint32_t plain_mode = 0x80083140;

    // A model of the file as a display list, coloured by its vertices. It's drawn with the matrix that's set.
    uint32_t model(uint8_t* rdram, const std::vector<int16_t>& from) {
        std::vector<uint32_t> list;
        auto put = [&](uint32_t a, uint32_t b) { list.push_back(a); list.push_back(b); };
        put(0xE7000000, 0);
        put(0xD9FFF9FF, 0); // both sides
        put(0xD9FDFFFF, 0); // not lit
        put(0xFCFFFFFF, 0xFFFE793C); // the vertices' colours
        put(0xD7000000, 0);
        put(0xDE000000, plain_mode);
        put(0xF8000000, 0x000000FF); // that mode mixes in the fog's colour, and Conker's round shadow, drawn before, leaves it black
        for (const int16_t* p = from.data(); *p;) {
            if (*p < 0) { p++; continue; } // (a material: there's only the one)
            const int vertices = *p++, triangles = *p++;
            const uint32_t at = take(vertices * 16), normals = take(vertices * 2);
            for (int i = 0; i < vertices; i++, p += 11) {
                word(rdram, at + i * 16, (uint32_t)(uint16_t)p[0] << 16 | (uint16_t)p[1]);
                word(rdram, at + i * 16 + 4, (uint32_t)(uint16_t)p[2] << 16 | (uint8_t)(int8_t)p[5]);
                word(rdram, at + i * 16 + 8, (uint32_t)(uint16_t)p[9] << 16 | (uint16_t)p[10]);
                word(rdram, at + i * 16 + 12, (uint32_t)p[6] << 24 | (uint32_t)p[7] << 16 | (uint32_t)p[8] << 8 | 255u);
                MEM_B(i * 2, (gpr)(int32_t)normals) = (int8_t)p[3];
                MEM_B(i * 2 + 1, (gpr)(int32_t)normals) = (int8_t)p[4];
            }
            put(0xDC38000E, normals);
            put(0x01000000 | vertices << 12 | vertices << 1, at);
            for (int i = 0; i < triangles; i++, p += 3) put(0x05000000 | (p[0] * 2) << 16 | (p[1] * 2) << 8 | (p[2] * 2), 0);
        }
        put(0xE7000000, 0);
        put(0xD9FFFFFF, 0x00020400);
        put(0xDF000000, 0);
        const uint32_t start = take((uint32_t)list.size() * 4);
        for (size_t i = 0; i < list.size(); i++) word(rdram, start + (uint32_t)i * 4, list[i]);
        return start;
    }

    enum Model { SignSnow, Bar, BarLightsA, BarLightsB, ModelCount };
    uint32_t models[ModelCount] = {};
    uint32_t matrices = 0; // four frames' worth, 32 to a frame (the first ones: the hats')
    // Makes them the first time. False if the file isn't there: then there's no Christmas.
    bool ready(uint8_t* rdram) {
        static int state = 0;
        if (state) return state > 0;
        state = -1;
        std::ifstream in(recompui::file::get_asset_path("christmas.bin"), std::ios::binary);
        uint32_t count = 0, lengths[ModelCount] = {};
        in.read((char*)&count, 4);
        if (!in || count != ModelCount) { std::printf("[christmas] no models\n"); return false; }
        in.read((char*)lengths, sizeof(lengths));
        for (int i = 0; i < ModelCount; i++) {
            std::vector<int16_t> from(lengths[i]);
            in.read((char*)from.data(), (std::streamsize)lengths[i] * 2);
            if (!in || from.empty() || from.back() != 0) { std::printf("[christmas] the models can't be read\n"); return false; }
            models[i] = model(rdram, from);
        }
        matrices = take(64 * 32 * 4);
        std::printf("[christmas] models: %u KB\n", (data - memory) / 1024);
        state = 1;
        return true;
    }

    // Who has a hat: the character (its object's byte 4), its head's matrix, and the hat's size and place on it. Every head has x across,
    // y up and z out of the face, as the hat does.
    struct Head { uint8_t who; uint32_t bone; float size, x, y, z, back, side; };
    const Head heads[] = {
        { 0x00, 0x300, 1.02f, 0, 47, 14, -3, 0 },    // Conker
        { 0x58, 0x100, 0.86f, 0, 36, 0, -8, 0 },    // the soldiers
        { 0xB5, 0x100, 0.97f, 0, 33, 1, -8, 0 },    // behind the counter
        { 0x70, 0x100, 0.95f, 0, 38, 20, -14, 0 },   // Gregg, over his hood
        { 0x3A, 0x140, 1.05f, 0, 58, 0, -8, 0 },    // the one in the fire
        { 0xB7, 0x140, 0.76f, 0, 6, 8, -8, 0 },    // the band
        { 0xB8, 0x140, 0.76f, 0, 6, 8, -8, 0 },
        { 0xB9, 0x140, 0.76f, 0, 6, 8, -8, 0 },
    };

    uint32_t begun = 0;
    int frame = 0, hats_drawn = 0;
    bool scene_drawn = false;
    uint32_t frame_matrix(int n) { return matrices + (frame & 3) * 64 * 32 + n * 64; }

}

bool conker::christmas::on() {
    const uint32_t c = choice;
    return c == 0 ? season() : c == 1;
}

void conker::christmas::prepare(uint8_t* rdram) {
    if (on()) ready(rdram);
}

bool conker::christmas::season() {
    // Testing: CONKER_TEST_DATE=MMDD, as if it were that day.
    static const int pretend = std::getenv("CONKER_TEST_DATE") != nullptr ? std::atoi(std::getenv("CONKER_TEST_DATE")) : 0;
    if (pretend != 0) return pretend >= 1218 || pretend <= 103;
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return (local.tm_mon == 11 && local.tm_mday >= 18) || (local.tm_mon == 0 && local.tm_mday <= 3);
}

void conker::christmas::set_choice(uint32_t c) { choice = c; }

bool conker::christmas::keeps_opening() { return choice != 2 && season(); }

// Whether this frame is one of ours. Asked for the date once a frame.
static bool here(uint8_t* rdram) {
    static int asked = -1; static bool on = false;
    if (asked != frame) { asked = frame; on = conker::christmas::on(); }
    const uint32_t r = room(rdram);
    return on && (r == opening || r == bar) && ready(rdram);
}

// An object's drawing starts here in the list (interpolation.cpp).
void conker::christmas::object_begin(uint32_t list) { begun = list; }

// And ends: `list` is where to go on. The Rareware sign gets its snow, and heads their hats.
void conker::christmas::object_end(uint8_t* rdram, uint32_t object, uint32_t& list) {
    if (!here(rdram)) return;
    bool drawn = false;
    for (uint32_t a = begun; a < list && !drawn; a += 8) drawn = get(rdram, a) == 0xDE000000u;
    if (!drawn || hats_drawn >= 20) return;
    if (room(rdram) == opening && object == 2) { // the sign, which has one bone
        word(rdram, list, 0xDA380003); word(rdram, list + 4, 0x03000000);
        word(rdram, list + 8, 0xDE000000); word(rdram, list + 12, models[SignSnow]);
        list += 16;
        return;
    }
    if (room(rdram) == opening && object != 0) return;
    const uint8_t who = MEM_BU(4, (gpr)(int32_t)(objects + object * object_size));
    for (const Head& h : heads) {
        if (h.who != who || (who == 0 && object != 0)) continue;
        const uint32_t m = frame_matrix(hats_drawn++);
        matrix(rdram, m, h.size, h.x, h.y, h.z, h.back, h.side);
        word(rdram, list, 0xDA380003); word(rdram, list + 4, 0x03000000 | h.bone);
        word(rdram, list + 8, 0xDA380001); word(rdram, list + 12, m);
        word(rdram, list + 16, 0xDE000000); word(rdram, list + 20, conker::santa_hat(rdram));
        list += 24;
        return;
    }
}

// Before a frame's first object: the bar's decorations, in matrix groups of their own.
void conker::christmas::scene(uint8_t* rdram, uint32_t& list) {
    if (scene_drawn || room(rdram) != bar || !here(rdram)) return;
    scene_drawn = true;
    const uint32_t m = frame_matrix(20);
    matrix(rdram, m, 0.25f, 0, 0, 0);
    auto draw = [&](Model what, uint32_t id) {
        conker::interpolation::begin_group(rdram, list, id);
        word(rdram, list, 0xDA380003); word(rdram, list + 4, m);
        word(rdram, list + 8, 0xDE000000); word(rdram, list + 12, models[what]);
        list += 16;
        conker::interpolation::end_group(rdram, list);
    };
    draw(Bar, 0x58420000);
    draw(std::fmod(room_seconds(rdram), 1.6) < 0.8 ? BarLightsA : BarLightsB, 0x58420001);
}

// Once a frame, before anything of it is drawn (photo_mode.cpp).
void conker::christmas::new_frame() { frame++; scene_drawn = false; hats_drawn = 0; }

// ---- Snow on the menus' words. Each word (GAME1, OPTIONS, PLAY...) is a picture in pieces side by side, drawn by func_151ED430. The snow
// is made from the word's own shape, four times as fine, the first time it's seen, and drawn over it in the same way and light.
namespace {
    struct Piece { uint32_t pixels; int kind; float x0, y0, x1, y1; int width, height; }; // kind: format and size, as in the command
    struct SnowTile { uint32_t pixels; float x, y; };      // where, in the word's pixels
    constexpr int fine = 4, tile = 32, inner = 30, margin = 5; // snow pixels to one of the word's; a tile's, and those shown; room around
    std::map<uint64_t, std::vector<SnowTile>> snows;
    uint32_t picture_start = 0;

    float scatter(uint32_t x) { x = (x ^ 61) ^ (x >> 16); x *= 9; x ^= x >> 4; x *= 0x27d4eb2d; x ^= x >> 15; return (x & 0xFFFF) / 65535.0f; }

    void blur(std::vector<float>& v, int w, int h, int r) { // a box, twice each way
        std::vector<float> t(v.size());
        for (int pass = 0; pass < 2; pass++) {
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float s = 0; for (int i = -r; i <= r; i++) s += v[y * w + std::clamp(x + i, 0, w - 1)]; t[y * w + x] = s / (2 * r + 1); }
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float s = 0; for (int i = -r; i <= r; i++) s += t[std::clamp(y + i, 0, h - 1) * w + x]; v[y * w + x] = s / (2 * r + 1); }
        }
    }

    float alpha(uint8_t* rdram, const Piece& p, int x, int y) {
        // Every other row's halves are swapped, as the N64's texture memory wants them.
        if (p.kind == 3) return MEM_BU(3, (gpr)(int32_t)(p.pixels + y * p.width * 4 + ((y & 1) ? x ^ 2 : x) * 4)) / 255.0f;
        return (MEM_BU(1, (gpr)(int32_t)(p.pixels + y * p.width * 2 + ((y & 1) ? x ^ 2 : x) * 2)) & 1) ? 1.0f : 0.0f;
    }

    std::vector<SnowTile> make_snow(uint8_t* rdram, const std::vector<Piece>& pieces) {
        const int pw = pieces[0].width, ph = pieces[0].height, sw = pw * (int)pieces.size();
        std::vector<float> word_alpha(sw * ph);
        for (size_t i = 0; i < pieces.size(); i++) for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) word_alpha[y * sw + i * pw + x] = alpha(rdram, pieces[i], x, y);
        const int w = (sw + 2 * margin) * fine, h = (ph + 2 * margin) * fine;
        std::vector<float> shape(w * h);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            const int sx = x / fine - margin, sy = y / fine - margin;
            shape[y * w + x] = sx < 0 || sy < 0 || sx >= sw || sy >= ph ? 0.0f : word_alpha[sy * sw + sx];
        }
        blur(shape, w, h, 2);
        // Lumps: what hangs over the edge, thicker here and there.
        std::vector<float> lump(w);
        for (int x = 0; x < w; x++) { const float at = x / 13.0f; const int i = (int)at; const float k = at - i, e = k * k * (3 - 2 * k); lump[x] = scatter(i * 7 + 3) * (1 - e) + scatter(i * 7 + 10) * e; }
        std::vector<float> cap(w * h);
        for (int x = 0; x < w; x++) for (int y = 0; y < h; y++) {
            if (shape[y * w + x] <= 0.5f) continue;
            for (int i = std::max(0, y - 6); i < std::min(h, y + 3 + (int)(16 * lump[x])); i++) cap[i * w + x] = 1.0f;
            break;
        }
        blur(cap, w, h, 2);
        std::vector<float> soft = cap;
        for (float& v : soft) v = std::clamp((v - 0.42f) * 5.0f, 0.0f, 1.0f);
        std::vector<float> round = soft; blur(round, w, h, 3);
        std::vector<float> under = soft; blur(under, w, h, 1);
        std::vector<uint32_t> out(w * h);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            const float a = soft[y * w + x], shadow = 0.55f * under[std::max(0, y - 4) * w + x] * (shape[y * w + x] > 0.5f ? 1.0f : 0.0f);
            const float slope = round[std::min(h - 1, y + 2) * w + x] - round[std::max(0, y - 2) * w + x];
            const float lit = std::clamp(0.62f + slope * 1.1f, 0.0f, 1.0f), whole = a + shadow * (1 - a);
            if (whole <= 0.004f) continue;
            const float c[3] = { 176 + 79 * lit, 200 + 55 * lit, 242 + 13 * lit }, d[3] = { 30, 18, 40 };
            uint32_t v = 0;
            for (int i = 0; i < 3; i++) v = v << 8 | (uint32_t)std::lround((c[i] * a + d[i] * shadow * (1 - a)) / whole);
            out[y * w + x] = v << 8 | (uint32_t)std::lround(whole * 255);
        }
        std::vector<SnowTile> tiles;
        for (int ty = 0; ty < h; ty += inner) for (int tx = 0; tx < w; tx += inner) {
            auto pixel = [&](int x, int y) { x += tx - 1; y += ty - 1; return x < 0 || y < 0 || x >= w || y >= h ? 0u : out[y * w + x]; };
            bool any = false;
            for (int y = 0; y < tile && !any; y++) for (int x = 0; x < tile && !any; x++) any = (pixel(x, y) & 0xFF) != 0;
            if (!any || !fits(tile * tile * 4)) continue;
            const uint32_t at = take(tile * tile * 4);
            for (int y = 0; y < tile; y++) for (int x = 0; x < tile; x++) {
                uint32_t v = pixel(x, y); if (!(v & 0xFF)) v = 0xD8E4F800;
                word(rdram, at + y * tile * 4 + ((y & 1) ? x ^ 2 : x) * 4, v);
            }
            tiles.push_back({ at, (float)tx / fine - margin, (float)ty / fine - margin });
        }
        return tiles;
    }
}

// Hook: func_151ED430 (a picture), its start ($a0 the display list) and its end ($v0 where to go on).
extern "C" void conker_christmas_picture_begin(uint8_t* rdram, recomp_context* ctx) { picture_start = (uint32_t)ctx->r4; }

extern "C" void conker_christmas_picture_end(uint8_t* rdram, recomp_context* ctx) {
    if (room(rdram) != bar || !here(rdram)) return;
    std::vector<Piece> pieces;
    uint32_t image = 0, end = (uint32_t)ctx->r2; int kind = 0, width = 0, height = 0;
    for (uint32_t a = picture_start; a < end; a += 8) {
        const uint32_t w0 = get(rdram, a), w1 = get(rdram, a + 4);
        switch (w0 >> 24) {
        case 0xFD: image = w1; kind = (w0 >> 21 & 7) << 2 | (w0 >> 19 & 3); break;
        case 0xF2: width = (int)((w1 >> 12 & 0xFFF) >> 2) + 1; height = (int)((w1 & 0xFFF) >> 2) + 1; break;
        case 0xE4: pieces.push_back({ image, kind, (w1 >> 12 & 0xFFF) / 4.0f, (w1 & 0xFFF) / 4.0f, (w0 >> 12 & 0xFFF) / 4.0f, (w0 & 0xFFF) / 4.0f, width, height }); a += 16; break;
        default: break;
        }
    }
    static const bool probe = std::getenv("CONKER_PROBE") != nullptr;
    if (probe && !pieces.empty()) {
        static std::map<uint32_t, bool> told;
        if (!told[pieces[0].pixels]) { told[pieces[0].pixels] = true; std::printf("[christmas] picture %08X kind %d, %zu of %dx%d at %.1f %.1f - %.1f %.1f, from %08X\n", pieces[0].pixels, pieces[0].kind, pieces.size(), width, height, pieces[0].x0, pieces[0].y0, pieces.back().x1, pieces.back().y1, (unsigned)ctx->r31); }
    }
    if (pieces.size() < 2 || pieces.size() > 4) return; // the words
    for (const Piece& p : pieces) {
        if ((p.kind != 3 && p.kind != 2) || p.width != pieces[0].width || p.height != pieces[0].height || p.width % 4 || p.width > 64 || p.height > 64 || p.y0 != pieces[0].y0 || p.x0 <= 0.0f || (p.pixels >> 24) != 0x80) return;
    }
    uint64_t id = 1469598103934665603ull; // what's in it, not only where: the game reuses the memory
    for (const Piece& p : pieces) for (int i = 0; i < p.width * p.height * (p.kind == 3 ? 4 : 2); i += 28) id = (id ^ get(rdram, (p.pixels + i) & ~3u)) * 1099511628211ull;
    auto found = snows.find(id);
    if (found == snows.end()) {
        if (snows.size() > 60) return;
        found = snows.emplace(id, make_snow(rdram, pieces)).first;
    }
    const float scale_x = (pieces[0].x1 - pieces[0].x0) / pieces[0].width, scale_y = (pieces[0].y1 - pieces[0].y0) / pieces[0].height;
    if (scale_x <= 0.05f || scale_y <= 0.05f) return;
    uint32_t list = end;
    auto put = [&](uint32_t a, uint32_t b) { word(rdram, list, a); word(rdram, list + 4, b); list += 8; };
    put(0xE7000000, 0); put(0xF5180000, 0x07000000); put(0xF5181000, 0x00094250); put(0xF2000000, 0x0007C07C);
    const uint32_t step_x = (uint32_t)std::lround(1024.0f * fine / scale_x), step_y = (uint32_t)std::lround(1024.0f * fine / scale_y);
    for (const SnowTile& t : found->second) {
        const int x0 = (int)std::lround((pieces[0].x0 + t.x * scale_x) * 4), y0 = (int)std::lround((pieces[0].y0 + t.y * scale_y) * 4);
        const int x1 = (int)std::lround((pieces[0].x0 + (t.x + (float)inner / fine) * scale_x) * 4), y1 = (int)std::lround((pieces[0].y0 + (t.y + (float)inner / fine) * scale_y) * 4);
        if (x0 < 0 || y0 < 0) continue;
        put(0xE7000000, 0); put(0xFD180000, t.pixels); put(0xF3000000, 0x073FF000);
        put(0xE4000000 | (uint32_t)(x1 & 0xFFF) << 12 | (uint32_t)(y1 & 0xFFF), (uint32_t)(x0 & 0xFFF) << 12 | (uint32_t)(y0 & 0xFFF));
        put(0xE1000000, 32u << 16 | 32u); put(0xF1000000, step_x << 16 | step_y); // from the second pixel of the tile
    }
    put(0xE7000000, 0);
    ctx->r2 = (gpr)(int32_t)list;
}
