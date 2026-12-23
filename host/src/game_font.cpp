// The game's own speech bubble letters as a font our menus can use (Photo Mode).
//
// func_150417AC draws the bubbles' text. Each letter is an 8 bit picture of 224 bytes at 0x800C68B0 (the pointer
// at 0x80085990), its rows a multiple of 8 wide with every other row's words swapped, as the N64's texture memory
// wants them. Its width, height, and the offsets it is drawn at are 4 bytes at 0x800CBBD0 (0x80085994). The order of
// the letters is the text ending just before the pointers. They are some 10 pixels high, so they're traced
// as outlines rather than stretched: sharp at any size.
#include "game_font.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <string>

namespace {
    constexpr uint32_t font_pointers = 0x85990;
    constexpr uint32_t letter_order_end = 0x8598E;   // (the text's last letter, '@')
    constexpr uint32_t ram_size = 0x800000;
    constexpr int letter_count = 95;
    constexpr int letter_bytes = 224;
    constexpr int baseline = 11;       // rows from the top of a line to the bottom of the capitals
    constexpr int unit = 64;           // font units to a pixel
    constexpr int units_per_em = 900;  // the capitals about 0.7 of the size, as in most fonts
    constexpr int fine = 4;            // the tracing grid's steps to a pixel
    constexpr float edge = 100.0f;     // how light (of 255) is inside a letter

    struct Point { float x, y; };
    using Loop = std::vector<Point>;

    uint8_t byte_at(const uint8_t* rdram, uint32_t address) {
        return rdram[address ^ 3];
    }

    uint32_t word_at(const uint8_t* rdram, uint32_t address) {
        return (uint32_t)byte_at(rdram, address) << 24 | byte_at(rdram, address + 1) << 16 |
            byte_at(rdram, address + 2) << 8 | byte_at(rdram, address + 3);
    }

    // Catmull-Rom weights.
    std::array<float, 4> weights(float t) {
        return { ((-0.5f * t + 1.0f) * t - 0.5f) * t, (1.5f * t - 2.5f) * t * t + 1.0f,
            ((-1.5f * t + 2.0f) * t + 0.5f) * t, (0.5f * t - 0.5f) * t * t };
    }

    // The outlines of a picture, in pixels from its top left, the inside always on the same side.
    std::vector<Loop> trace(const std::vector<uint8_t>& pixels, int width, int height, bool marker) {
        auto pixel = [&](int x, int y) {
            return x < 0 || y < 0 || x >= width || y >= height ? 0.0f : (float)pixels[y * width + x];
        };
        // The picture, smoothed on a finer grid with an empty border.
        const int gw = (width + 3) * fine + 1, gh = (height + 3) * fine + 1;
        std::vector<float> grid(gw * gh);
        for (int gy = 0; gy < gh; gy++) {
            const float py = (float)gy / fine - 1.5f;
            const int iy = (int)std::floor(py);
            const auto wy = weights(py - iy);
            for (int gx = 0; gx < gw; gx++) {
                const float px = (float)gx / fine - 1.5f;
                const int ix = (int)std::floor(px);
                const auto wx = weights(px - ix);
                float value = 0.0f;
                for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
                    value += wy[j] * wx[i] * pixel(ix - 1 + i, iy - 1 + j);
                }
                const bool border = gx == 0 || gy == 0 || gx == gw - 1 || gy == gh - 1;
                grid[gy * gw + gx] = border ? 0.0f : value;
            }
        }
        if (marker) {
            // A fatter pen: every point as light as the lightest within half a pixel or so.
            constexpr float pen = 0.5f * fine;
            const std::vector<float> thin = grid;
            for (int gy = 1; gy < gh - 1; gy++) for (int gx = 1; gx < gw - 1; gx++) {
                float value = 0.0f;
                for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) {
                    const float over = std::sqrt((float)(i * i + j * j)) - pen; // fades out at the pen's edge
                    if (over >= 1.0f || gx + i < 0 || gy + j < 0 || gx + i >= gw || gy + j >= gh) continue;
                    value = std::max(value, thin[(gy + j) * gw + gx + i] * (over > 0.0f ? 1.0f - over : 1.0f));
                }
                grid[gy * gw + gx] = value;
            }
        }
        // Marching squares. Each crossed side of a square is a point (its number: the grid point it starts from, twice,
        // plus one for the upright ones), and each square joins its points, from -> to.
        auto at = [&](int x, int y) { return grid[y * gw + x]; };
        std::map<int, int> next;
        auto side = [&](int x, int y, int s) { // 0 top, 1 right, 2 bottom, 3 left
            switch (s) {
                case 0: return (y * gw + x) * 2;
                case 1: return (y * gw + x + 1) * 2 + 1;
                case 2: return ((y + 1) * gw + x) * 2;
                default: return (y * gw + x) * 2 + 1;
            }
        };
        for (int y = 0; y + 1 < gh; y++) for (int x = 0; x + 1 < gw; x++) {
            const bool in[4] = { at(x, y) > edge, at(x + 1, y) > edge, at(x + 1, y + 1) > edge, at(x, y + 1) > edge };
            // Going round the square, the outline comes in where the inside starts and goes out where it ends.
            int starts[2], ends[2], count = 0, end_count = 0;
            for (int s = 0; s < 4; s++) {
                if (!in[s] && in[(s + 1) % 4]) starts[count++] = s;
                if (in[s] && !in[(s + 1) % 4]) ends[end_count++] = s;
            }
            for (int i = 0; i < count; i++) {
                // The end that follows this start.
                int best = ends[0], best_step = 5;
                for (int j = 0; j < end_count; j++) {
                    const int step = (ends[j] - starts[i] + 4) % 4;
                    if (step < best_step) { best_step = step; best = ends[j]; }
                }
                next[side(x, y, best)] = side(x, y, starts[i]);
            }
        }
        auto place = [&](int id) {
            const int x = (id / 2) % gw, y = (id / 2) / gw;
            const bool upright = id & 1;
            const float a = at(x, y), b = upright ? at(x, y + 1) : at(x + 1, y);
            const float t = (edge - a) / (b - a);
            return Point{ (x + (upright ? 0.0f : t)) / fine - 1.0f, (y + (upright ? t : 0.0f)) / fine - 1.0f };
        };
        std::vector<Loop> loops;
        while (!next.empty()) {
            Loop loop;
            int id = next.begin()->first;
            for (auto it = next.find(id); it != next.end(); it = next.find(id)) {
                loop.push_back(place(id));
                id = it->second;
                next.erase(it);
            }
            // Specks aren't kept.
            float area = 0.0f;
            for (size_t i = 0; i < loop.size(); i++) {
                const Point& p = loop[i];
                const Point& q = loop[(i + 1) % loop.size()];
                area += p.x * q.y - q.x * p.y;
            }
            if (std::abs(area) / 2.0f < 0.15f) continue;
            // Evenly spaced points, half a pixel apart: the font's curves run between their middles, which rounds
            // off the steps.
            float length = 0.0f;
            for (size_t i = 0; i < loop.size(); i++) {
                const Point& p = loop[i];
                const Point& q = loop[(i + 1) % loop.size()];
                length += std::hypot(q.x - p.x, q.y - p.y);
            }
            const int count = std::max(6, (int)std::lround(length / 0.55f));
            Loop even;
            float along = 0.0f;
            for (size_t i = 0; i < loop.size() && (int)even.size() < count; i++) {
                const Point& p = loop[i];
                const Point& q = loop[(i + 1) % loop.size()];
                const float step = std::hypot(q.x - p.x, q.y - p.y);
                while ((int)even.size() < count && length * even.size() / count <= along + step) {
                    const float t = step > 0.0f ? (length * even.size() / count - along) / step : 0.0f;
                    even.push_back({ p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t });
                }
                along += step;
            }
            loops.push_back(std::move(even));
        }
        return loops;
    }

    struct Bytes : std::vector<uint8_t> {
        void u8(int v) { push_back((uint8_t)v); }
        void u16(int v) { u8(v >> 8); u8(v); }
        void u32(uint32_t v) { u16((int)(v >> 16)); u16((int)(v & 0xFFFF)); }
        void align() { while (size() % 4 != 0) u8(0); }
    };

    struct Glyph {
        Bytes data;
        int advance = 0;
        int left = 0;
    };

    Glyph make_glyph(const std::vector<Loop>& loops, int x_offset, int y_offset, int advance) {
        Glyph glyph;
        glyph.advance = advance;
        if (loops.empty()) return glyph;
        std::vector<std::array<int, 2>> points;
        std::vector<int> ends;
        for (const Loop& loop : loops) {
            for (const Point& p : loop) {
                points.push_back({ (int)std::lround((p.x + x_offset) * unit), (int)std::lround((baseline - y_offset - p.y) * unit) });
            }
            ends.push_back((int)points.size() - 1);
        }
        int low[2] = { 32767, 32767 }, high[2] = { -32768, -32768 };
        for (const auto& p : points) for (int i = 0; i < 2; i++) {
            low[i] = std::min(low[i], p[i]);
            high[i] = std::max(high[i], p[i]);
        }
        Bytes& d = glyph.data;
        glyph.left = low[0];
        d.u16((int)loops.size());
        d.u16(low[0]); d.u16(low[1]); d.u16(high[0]); d.u16(high[1]);
        for (int e : ends) d.u16(e);
        d.u16(0); // no instructions
        for (size_t i = 0; i < points.size(); i++) d.u8(0); // every point off the curve, the coordinates 16 bit
        for (int axis = 0; axis < 2; axis++) {
            int before = 0;
            for (const auto& p : points) {
                d.u16(p[axis] - before);
                before = p[axis];
            }
        }
        d.align();
        return glyph;
    }
}

std::vector<uint8_t> conker::trace_game_font(const uint8_t* rdram, bool marker) {
    const uint32_t pictures = word_at(rdram, font_pointers) - 0x80000000u;
    const uint32_t sizes = word_at(rdram, font_pointers + 4) - 0x80000000u;
    if (pictures > ram_size - letter_count * letter_bytes || sizes > ram_size - letter_count * 4) return {};
    const uint32_t order = letter_order_end - (letter_count - 1);
    if (byte_at(rdram, order) != '0' || byte_at(rdram, order + 10) != 'A' || byte_at(rdram, order + 35) != 'Z') return {};

    std::vector<Glyph> glyphs(2); // the first stands for what's missing, the second is the space
    glyphs[0].advance = glyphs[1].advance = 11 * unit / 2;
    std::map<int, int> characters;
    characters[' '] = characters[0xA0] = 1;
    for (int c = 0; c < letter_count; c++) {
        const int width = byte_at(rdram, sizes + c * 4), height = byte_at(rdram, sizes + c * 4 + 1);
        const int row = (width + 7) & ~7;
        if (width == 0 || height == 0 || row * height > letter_bytes) return {};
        std::vector<uint8_t> pixels(width * height);
        for (int y = 0; y < height; y++) for (int x = 0; x < width; x++) {
            pixels[y * width + x] = byte_at(rdram, pictures + c * letter_bytes + y * row + ((y & 1) ? x ^ 4 : x));
        }
        const int character = byte_at(rdram, order + c);
        characters.emplace(character, (int)glyphs.size());
        std::vector<Loop> loops = trace(pixels, width, height, marker);
        if (character == 'O') {
            // The game has no degree sign: a small raised O.
            std::vector<Loop> small = loops;
            for (Loop& loop : small) for (Point& p : loop) p = { p.x * 0.42f + 0.5f, p.y * 0.42f };
            characters.emplace(0xB0, (int)glyphs.size());
            characters[character] = (int)glyphs.size() + 1;
            glyphs.push_back(make_glyph(small, 0, 0, 5 * unit));
        }
        glyphs.push_back(make_glyph(loops, byte_at(rdram, sizes + c * 4 + 2),
            byte_at(rdram, sizes + c * 4 + 3), width * unit + (marker ? unit * 3 / 4 : 0)));
    }
    for (int c = 'a'; c <= 'z'; c++) {
        if (const auto capital = characters.find(c - 32); capital != characters.end()) characters.emplace(c, capital->second);
    }

    Bytes glyf, loca, hmtx;
    int max_points = 0, max_contours = 0, max_advance = 0;
    for (const Glyph& g : glyphs) {
        loca.u32((uint32_t)glyf.size());
        glyf.insert(glyf.end(), g.data.begin(), g.data.end());
        hmtx.u16(g.advance);
        hmtx.u16(g.left);
        max_advance = std::max(max_advance, g.advance);
        if (!g.data.empty()) {
            const int contours = g.data[0] << 8 | g.data[1];
            max_contours = std::max(max_contours, contours);
            max_points = std::max(max_points, (g.data[10 + contours * 2 - 2] << 8 | g.data[10 + contours * 2 - 1]) + 1);
        }
    }
    loca.u32((uint32_t)glyf.size());
    constexpr int ascent = 12 * unit, descent = 3 * unit;

    Bytes head;
    head.u32(0x00010000); head.u32(0x00010000); head.u32(0); head.u32(0x5F0F3CF5);
    head.u16(0); head.u16(units_per_em);
    for (int i = 0; i < 4; i++) head.u32(0); // dates
    head.u16(-unit); head.u16(-descent); head.u16(max_advance + unit); head.u16(ascent + unit);
    head.u16(0); head.u16(8); head.u16(2); head.u16(1); head.u16(0);

    Bytes hhea;
    hhea.u32(0x00010000); hhea.u16(ascent); hhea.u16(-descent); hhea.u16(0); hhea.u16(max_advance);
    hhea.u16(0); hhea.u16(0); hhea.u16(max_advance); hhea.u16(1);
    for (int i = 0; i < 7; i++) hhea.u16(0);
    hhea.u16((int)glyphs.size());

    Bytes maxp;
    maxp.u32(0x00010000); maxp.u16((int)glyphs.size()); maxp.u16(max_points); maxp.u16(max_contours);
    maxp.u16(0); maxp.u16(0); maxp.u16(1);
    for (int i = 0; i < 8; i++) maxp.u16(0);

    // A segment for each character (they're few).
    Bytes cmap;
    const int segments = (int)characters.size() + 1;
    int power = 1, log = 0;
    while (power * 2 <= segments) { power *= 2; log++; }
    cmap.u16(0); cmap.u16(1); cmap.u16(3); cmap.u16(1); cmap.u32(12);
    cmap.u16(4); cmap.u16(16 + segments * 8); cmap.u16(0);
    cmap.u16(segments * 2); cmap.u16(power * 2); cmap.u16(log); cmap.u16((segments - power) * 2);
    for (const auto& c : characters) cmap.u16(c.first);
    cmap.u16(0xFFFF); cmap.u16(0);
    for (const auto& c : characters) cmap.u16(c.first);
    cmap.u16(0xFFFF);
    for (const auto& c : characters) cmap.u16(c.second - c.first);
    cmap.u16(1);
    for (int i = 0; i < segments; i++) cmap.u16(0);

    Bytes name;
    const std::string names[] = { marker ? "Conker Marker" : "Conker Bubble", "Regular" };
    name.u16(0); name.u16(2); name.u16(6 + 2 * 12);
    int offset = 0;
    for (int i = 0; i < 2; i++) {
        name.u16(3); name.u16(1); name.u16(0x409); name.u16(i + 1); name.u16((int)names[i].size() * 2); name.u16(offset);
        offset += (int)names[i].size() * 2;
    }
    for (const std::string& n : names) for (char c : n) name.u16(c);

    Bytes post;
    post.u32(0x00030000);
    for (int i = 0; i < 7; i++) post.u32(0);

    const std::pair<const char*, Bytes*> tables[] = { { "cmap", &cmap }, { "glyf", &glyf }, { "head", &head },
        { "hhea", &hhea }, { "hmtx", &hmtx }, { "loca", &loca }, { "maxp", &maxp }, { "name", &name }, { "post", &post } };
    constexpr int table_count = (int)std::size(tables);
    Bytes font;
    font.u32(0x00010000); font.u16(table_count); font.u16(128); font.u16(3); font.u16(table_count * 16 - 128);
    uint32_t at = 12 + table_count * 16;
    for (const auto& [tag, table] : tables) {
        const uint32_t size = (uint32_t)table->size();
        table->align();
        uint32_t sum = 0;
        for (size_t i = 0; i < table->size(); i += 4) {
            sum += (uint32_t)(*table)[i] << 24 | (*table)[i + 1] << 16 | (*table)[i + 2] << 8 | (*table)[i + 3];
        }
        for (int i = 0; i < 4; i++) font.u8(tag[i]);
        font.u32(sum); font.u32(at); font.u32(size);
        at += (uint32_t)table->size();
    }
    for (const auto& table : tables) font.insert(font.end(), table.second->begin(), table.second->end());
    return font;
}
