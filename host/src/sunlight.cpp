// Real Sunlight: each place outdoors has one sun (or moon) of its own, and a colour for the light of the sky and for the air. RT64 lights
// the finished 3D picture with them (render/rt64_conker_effects.cpp, patches/rt64_effects.patch). Places that aren't listed keep the
// game's light as it is.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "conker.hpp"

extern "C" volatile float rt64_conker_sun[16];
extern "C" volatile float rt64_conker_heaven[16];
extern "C" volatile float rt64_conker_place[24];
extern "C" volatile float rt64_conker_specks;
extern "C" volatile float rt64_conker_steps[64];
extern "C" volatile float rt64_conker_behind;
extern "C" volatile int rt64_conker_free_view;
extern "C" volatile int rt64_conker_shadows;
extern "C" volatile int rt64_conker_steel_room, rt64_conker_lava_room, rt64_conker_no_grass, rt64_conker_reflections;
extern volatile int conker_reflections_on; // photo_mode.cpp: the setting
volatile int conker_shadows_on = 0;  // the Shadows setting
volatile int conker_sunlight_on = 0; // the Real Sunlight setting

namespace {
    struct Light {
        float around, up; // where the sun is, in degrees: around the compass, and above the horizon
        float strength;
        float sun[3], sky[3], air[3];
        float thick; // how much there is of the air
    };

    // Its sky: the colours overhead and at the horizon, how much of it clouds cover, the hills far away, and the deep of the water with how
    // far one sees into it.
    struct Heaven {
        float high[3], cloudy;
        float low[3], shown;
        float hills[3], flowers; // (whether any grow there)
        float water[3], clear;
    };

    struct Place {
        bool has_sun = false, night = false, steel = false, lava = false, bare = false, dull = false;
        Light light = {};
        Heaven heaven = {};
        float mist[4] = {}, high = 60.0f, wet = 0.0f, ripples = 0.0f;
        float specks[3] = {}, many = 1.0f, rise = 0.0f, size = 0.0f, glowing = 0.0f, smooth = 0.0f;
        bool bubbles = false, has_tone = false;
        float bright[3] = {}, dark[3] = {}, vivid = 1.0f;
    };

    // places.txt, which tells what the words mean.
    std::map<int32_t, Place> read_places(const std::string& text) {
        std::map<int32_t, Place> places;
        Place* place = nullptr;
        std::istringstream lines(text);
        std::string line;
        while (std::getline(lines, line)) {
            unsigned room = 0;
            if (std::sscanf(line.c_str(), "[%x]", &room) == 1) {
                place = &places[(int32_t)room];
                continue;
            }
            std::istringstream words(line);
            std::string word;
            if (place == nullptr || !(words >> word) || word[0] == '#' || word[0] == ')') {
                continue;
            }
            auto read = [&](auto&... values) { (words >> ... >> values); };
            Light& l = place->light;
            Heaven& h = place->heaven;
            if (word == "like") { words >> std::hex >> room; *place = places[(int32_t)room]; }
            else if (word == "sun") { read(l.around, l.up, l.strength); place->has_sun = true; }
            else if (word == "sunlight") { read(l.sun[0], l.sun[1], l.sun[2]); }
            else if (word == "skylight") { read(l.sky[0], l.sky[1], l.sky[2]); }
            else if (word == "air") { read(l.air[0], l.air[1], l.air[2], l.thick); }
            else if (word == "high") { read(h.high[0], h.high[1], h.high[2]); }
            else if (word == "low") { read(h.low[0], h.low[1], h.low[2]); h.shown = 1.0f; }
            else if (word == "clouds") { read(h.cloudy); }
            else if (word == "moon") { h.shown = 2.0f; }
            else if (word == "hills") { read(h.hills[0], h.hills[1], h.hills[2]); }
            else if (word == "water") { read(h.water[0], h.water[1], h.water[2], h.clear); }
            else if (word == "mist") { read(place->mist[0], place->mist[1], place->mist[2], place->mist[3], place->high); }
            else if (word == "specks") { read(place->specks[0], place->specks[1], place->specks[2], place->many, place->rise, place->size); }
            else if (word == "glowing") { read(place->glowing); }
            else if (word == "bubbles") { place->bubbles = true; }
            else if (word == "smooth") { read(place->smooth); }
            else if (word == "wet") { read(place->wet); }
            else if (word == "ripples") { read(place->ripples); }
            else if (word == "tone") { read(place->bright[0], place->bright[1], place->bright[2], place->dark[0], place->dark[1], place->dark[2], place->vivid); place->has_tone = true; }
            else if (word == "flowers") { h.flowers = 1.0f; }
            else if (word == "night") { place->night = true; }
            else if (word == "steel") { place->steel = true; }
            else if (word == "lava") { place->lava = true; }
            else if (word == "bare") { place->bare = true; }
            else if (word == "dull") { place->dull = true; }
            else { std::printf("[places] what's \"%s\"?\n", word.c_str()); }
        }
        return places;
    }

    const Place& place_of(int32_t room) {
        static const char* const built_in =
#include "places.txt"
            ;
        static std::map<int32_t, Place> places = read_places(built_in);
        // Testing: the file itself, again each time it's saved.
        static const char* const file = std::getenv("CONKER_TEST_PLACES");
        static std::filesystem::file_time_type saved;
        static int calls = 0;
        if (file != nullptr && calls++ % 15 == 0) {
            std::error_code error;
            const auto now = std::filesystem::last_write_time(file, error);
            if (!error && now != saved) {
                saved = now;
                std::ifstream in(file);
                places = read_places(std::string(std::istreambuf_iterator<char>(in), {}));
                std::printf("[places] read: %zu\n", places.size());
            }
        }
        static const Place nothing;
        const auto found = places.find(room);
        return found != places.end() ? found->second : nothing;
    }

    constexpr uint32_t first_object = 0x800CC2D0; // Conker; then the others that move about (+0x14 position)
    constexpr uint32_t object_size = 0x32C;
    constexpr int object_count = 0x19;

    struct Step {
        float at[3] = {}, left = 0.0f;
    };
    Step trail[6];      // where Conker was
    int newest = 0;
    int32_t trail_room = -1;

    // Testing: CONKER_TEST_SUN="seconds and the 13 numbers of a light, ..." sets it then, wherever he is.
    struct Try {
        float from;
        Light light;
    };

    const std::vector<Try>& tries() {
        static const std::vector<Try> list = [] {
            std::vector<Try> found;
            const char* text = std::getenv("CONKER_TEST_SUN");
            while (text != nullptr && *text != 0) {
                float v[14];
                int used = 0;
                for (int i = 0; i < 14; i++) {
                    if (std::sscanf(text, "%f%n", &v[i], &used) != 1) {
                        return found;
                    }
                    text += used;
                }
                found.push_back({ v[0], { v[1], v[2], v[3], { v[4], v[5], v[6] }, { v[7], v[8], v[9] }, { v[10], v[11], v[12] }, v[13] } });
            }
            return found;
        }();
        return list;
    }
}

namespace {
    // By night a place keeps the game's own light and sky: when the sky the game draws is dark. (None drawn, under a roof: as it was.)
    bool is_day(int32_t room) {
        static int32_t last_room = -1;
        static bool day = true;
        static float usual = -1.0f; // over some seconds: a part of the sky can be darker
        static double last = 0.0, entered = 0.0;
        if (room != last_room) {
            last_room = room;
            day = true;
            usual = -1.0f;
            entered = conker::testing::game_seconds();
        }
        const float light = rt64_conker_behind;
        const double now = conker::testing::game_seconds();
        const float seconds = (float)std::clamp(now - last, 0.0, 0.1);
        last = now;
        // (At first it's still the last place's.)
        if (light >= 0.0f && (now - entered > 0.5 || now < entered)) {
            usual = usual < 0.0f ? light : usual + (light - usual) * (1.0f - std::exp(-seconds / 4.0f));
            day = usual > (day ? 0.11f : 0.14f); // (Windy's is 0.08 to 0.09 by night, and 0.17 to 0.64 by day)
        }
        static const bool listed = std::getenv("CONKER_TEST_PARTS") != nullptr; // testing
        static float told = -2.0f;
        if (listed && std::abs(light - told) > 0.03f) {
            told = light;
            std::printf("[behind] room %02X: %.2f %.2f %s\n", (unsigned)room, light, usual, day ? "day" : "night");
        }
        return day;
    }
}

void conker::sunlight::update(int32_t room) {
    rt64_conker_free_view = std::max(rt64_conker_free_view - 1, 0); // (set by the free camera each frame)
    const Place& place = place_of(room);
    const bool day = !place.night || is_day(room);
    const Light* light = nullptr;
    Heaven heaven = {};
    if (place.has_sun && day) {
        light = &place.light;
        heaven = place.heaven;
    }
    std::copy(place.heaven.water, place.heaven.water + 3, heaven.water);
    heaven.clear = place.heaven.clear;
    // The steel tunnels and tanks: their walls and floors get a sheen with Reflections.
    rt64_conker_steel_room = place.steel;
    // Lava, which lights what's near it with Light Glow.
    rt64_conker_lava_room = place.lava;
    // Richer World grows grass where the ground is green.
    rt64_conker_no_grass = place.bare;
    rt64_conker_reflections = conker_reflections_on != 0 && !place.dull;
    for (int i = 0; i < 16; i++) {
        rt64_conker_heaven[i] = reinterpret_cast<const float*>(&heaven)[i];
    }
    rt64_conker_sun[11] = heaven.flowers;
    // What it has of its own besides a sun. (The mist, the light off water and the tone are part of Real Sunlight, the specks of Richer
    // World, and the damp of Reflections.)
    const bool lit = conker_sunlight_on != 0;
    const float own[24] = {
        place.mist[0], place.mist[1], place.mist[2], lit ? place.mist[3] : 0.0f,
        place.high, place.wet, lit ? place.ripples : 0.0f, (lit && place.has_tone) ? 1.0f : 0.0f,
        place.specks[0], place.specks[1], place.specks[2], place.glowing,
        place.rise, place.size, place.bubbles ? 1.0f : 0.0f, place.smooth,
        place.bright[0], place.bright[1], place.bright[2], place.vivid,
        place.dark[0], place.dark[1], place.dark[2], 0.0f
    };
    std::copy(own, own + 24, rt64_conker_place);
    rt64_conker_specks = place.many;
    const float now = (float)conker::testing::game_seconds();
    for (const Try& t : tries()) {
        if (now >= t.from) {
            light = &t.light;
        }
    }

    const bool shines = conker_sunlight_on != 0 && light != nullptr && light->strength > 0.0f;
    rt64_conker_shadows = conker_shadows_on != 0 || shines || (lit && (place.mist[3] > 0.0f || place.ripples > 0.0f || place.has_tone));
    if (!shines) {
        rt64_conker_sun[3] = 0.0f;
        return;
    }
    const float turn = 3.14159265f / 180.0f, flat = std::cos(light->up * turn);
    rt64_conker_sun[0] = flat * std::cos(light->around * turn);
    rt64_conker_sun[1] = std::sin(light->up * turn);
    rt64_conker_sun[2] = flat * std::sin(light->around * turn);
    for (int i = 0; i < 3; i++) {
        rt64_conker_sun[4 + i] = light->sun[i];
        rt64_conker_sun[8 + i] = light->sky[i];
        rt64_conker_sun[12 + i] = light->air[i];
    }
    rt64_conker_sun[15] = light->thick;
    rt64_conker_sun[3] = light->strength;
}

// Every frame of the game: where Conker is and has just been, and the others near him. The grass and leaves of Richer World give way.
void conker::sunlight::steps(uint8_t* rdram, int32_t room) {
    auto place = [&](int i, float (&at)[3]) {
        const gpr object = (gpr)(int32_t)(first_object + i * object_size);
        if (MEM_W(0, object) == 0) {
            return false;
        }
        for (int k = 0; k < 3; k++) {
            const uint32_t word = (uint32_t)MEM_W(0x14 + k * 4, object);
            std::memcpy(&at[k], &word, 4);
        }
        return std::isfinite(at[0]) && std::isfinite(at[1]) && std::isfinite(at[2]);
    };

    if (room != trail_room) {
        trail_room = room;
        for (Step& step : trail) {
            step.left = 0.0f;
        }
    }
    for (Step& step : trail) {
        step.left = std::max(step.left - 1.0f / 40.0f, 0.0f); // (30 frames a second: it's up again in a little over one)
    }

    float now[3], out[16][4] = {};
    int used = 0;
    const bool here = place(0, now);
    // Testing: with a light to try out, also where he is, every few seconds (for CONKER_TEST_PLACE).
    static int frames = 0;
    if (here && !tries().empty() && frames++ % 60 == 0) {
        std::printf("[place] room %02X: %.0f %.0f %.0f\n", (unsigned)room, now[0], now[1], now[2]);
    }
    if (here) {
        const Step& last = trail[newest];
        if (last.left <= 0.0f || std::hypot(last.at[0] - now[0], last.at[1] - now[1], last.at[2] - now[2]) > 26.0f) {
            newest = (newest + 1) % 6;
            std::copy(now, now + 3, trail[newest].at);
        }
        trail[newest].left = 0.9f;
        out[used][0] = now[0], out[used][1] = now[1], out[used][2] = now[2], out[used][3] = 1.0f;
        used++;
        for (const Step& step : trail) {
            out[used][0] = step.at[0], out[used][1] = step.at[1], out[used][2] = step.at[2], out[used][3] = step.left;
            used++;
        }
        // (What he carries is at the same place.)
        std::vector<std::pair<float, Step>> others;
        static const bool listed = std::getenv("CONKER_TEST_PARTS") != nullptr; // testing: who else is here
        static int32_t told = -1;
        static int since = 0;
        since = room == told ? since + 1 : 0;
        told = room;
        for (int i = 1; i < object_count; i++) {
            Step other;
            if (place(i, other.at)) {
                if (listed && since == 45) {
                    std::printf("[near] %02X #%d %.0f %.0f %.0f\n", (unsigned)room, i, other.at[0], other.at[1], other.at[2]);
                }
                const float away = std::hypot(other.at[0] - now[0], other.at[1] - now[1], other.at[2] - now[2]);
                if (away > 20.0f && away < 3000.0f) {
                    others.push_back({ away, other });
                }
            }
        }
        std::sort(others.begin(), others.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < others.size() && used < 16; i++, used++) {
            std::copy(others[i].second.at, others[i].second.at + 3, out[used]);
            out[used][3] = 1.0f;
        }
    }
    for (int i = 0; i < 64; i++) {
        rt64_conker_steps[i] = out[i / 4][i % 4];
    }
}
