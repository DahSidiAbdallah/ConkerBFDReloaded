// Ledge Grab (Accessibility tab): when Conker walks off anything high (not a step), he catches the
// edge and hangs on, as he does on the barn's beams and some wooden platforms; and coming down from
// a jump just short of an edge, he catches it instead of falling back.
//
// The game already has the move. Falling, its movement step asks the collision for an edge to
// grab (func_15044380's second pass, func_150AC3E4), and if one is found func_1504CB98 turns Conker
// to it, hangs him from it (animation 0x42) and lets him climb up or drop. But the search only
// looks at ground triangles marked as grabbable (their flags, D_800DBE5C, with all of 0x0E000000
// set: the mask func_150AC3E4 passes the shared triangle walk at 0x150AC474). With the option on,
// when Conker has just walked off a real drop or comes down from a jump, the mask is cleared so
// every ground edge counts; everything else (where he hangs, the animations, climbing up,
// dropping) is the game's own.
//
// The search only takes an edge within 21 units of him (D_8009F6FC = 21 squared) once it's at his
// hands' height; walking off at speed he'd be 80 or 90 units out by then (on the game's own grab
// spots you're creeping along a beam). So his forward speed stops as he steps off: he drops
// straight down beside the edge, which is also what catching yourself looks like.
//
// The search only knows the level's own ground, not objects such as crates and boxes, which the
// game collides with separately. Walking off one of those, the edge is the one he just crossed: the
// last spot he stood on and the first he was in the air are on either side of it. When his hands
// come down to its height and the search found nothing, that edge is handed to the game's hang
// (func_1504CB98 reads the search's results at 0x15050ACC) the way the search would: the edge's
// height, the point he hangs from, and the way he faces (back toward it). The game hangs him where
// the point is, 79 below the top (its own grabs leave him about 14 units past the edge). Only over a
// real drop (170 from the top down to the ground under him): stepping off a slope that steepens, the
// search finds no edge either, and he used to hang against the slope with the ground just below.
//
// Opened up, the search takes edges the game never meant to be held, and the way it turns him to one
// (its found angle) can be the wrong way round: running off, or coming down beside an edge, he hung
// facing away from the wall, holding nothing, and pressing up to climb only took him further down.
// So once the search found an edge in a fall it was opened for, he's turned around if he'd face away
// from it: back the way he walked off, or toward the edge's point from where he is. The game's own
// grab spots, outside such a fall, are left alone.
//
// Coming down from a jump there's no edge he crossed, the search seldom finds the one ahead of him
// (it has to be within those 21 units at just the right moment) and never an object's. So then the
// ground ahead is looked at, as the camera does under its eye: a flat top his hands are level with,
// with a real drop on his side of it. Its edge is measured to his left and right as well, so that he
// hangs square to it, and corners' tips are left alone. An edge the search did find in a jump gets the
// same two checks: a real drop under him, and that he isn't moving away from it.
//
// One catch per fall: once he has hung, letting go or dropping doesn't catch again until he's back
// on the ground (otherwise letting go took several presses).
//
// The edge can go: a crate that hops about (Windy, in front of the barn) left him hanging in the air
// where it had been, or pushed him up still holding on. So while he hangs, his hands need a top to
// hold; without one, he lets go. Only where there was one to begin with: some of the game's own grab
// spots aren't ground.
//
// A safety net: hanging (0x42), climbing up (0x40) and hopping up (0xEA) never take him down, so if
// he's been in them a while and has slid down well below where he was, he's holding on to nothing (a
// player saw it once, near Bat's Tower's cogs: stuck in the climb, sinking down the wall). Then he
// lets go and falls as usual.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "recomp.h"
#include "conker.hpp"


namespace {
    constexpr int32_t player = (int32_t)0x800CC2D0;
    constexpr float walking_gravity = 5.0f; // walking off keeps it; a jump sets 6.2 (the spin 1.0)
    constexpr float high_enough = 100.0f;   // a drop bigger than this counts (steps and stairs don't; he hangs ~80 below the edge)
    constexpr float reach_fall = 160.0f;    // how far into the fall his hands can still reach the edge
    constexpr uint16_t hanging_animation = 0x42;
    // The search's results (func_150AC3E4), as func_1504CB98 reads them.
    constexpr int32_t found_edge_a = (int32_t)0x800CBDF4;   // -32768: none
    constexpr int32_t found_edge_b = (int32_t)0x800CBDF8;   // the edge's height + ... (he hangs 25 below it)
    constexpr int32_t found_angle_b = (int32_t)0x800CBD98;  // degrees; he faces it + 90
    constexpr int32_t found_x = (int32_t)0x800CBDFC;
    constexpr int32_t found_z = (int32_t)0x800CBD90;
    constexpr float none_found = -32768.0f;
    // Where the game hangs him from an edge it found: 79 below its top (so the result is top - 54,
    // less the 25 it takes off), a little past it.
    constexpr float hang_result_below_top = 54.0f;
    constexpr float hands_reach_below_top = 75.0f; // his hands come to the edge's height about here
    // Where he hangs: a little out from the last spot he stood on. He keeps his footing until his
    // middle is a little past the edge, so that spot is from about 10 inside the edge to 6 past it
    // (measured on a crate's edge); 6 more puts his hands at the edge within a few units, close
    // enough that climbing up (which carries him about 30 forward) lands him on top.
    constexpr float hang_from_last_ground = 6.0f;
    // He hangs 79 below the top: only with at least this much from the top down to the ground under
    // him, so his feet are well clear of it (a crate is about 270; a slope that steepens is far less).
    constexpr float drop_under_hang = 170.0f;

    struct Fall {
        bool grounded_seen = false;
        float last_ground[2] = {};  // the last spot he stood on
        bool walked_off = false;    // this frame: walking off a real drop
        bool first_air_seen = false;
        float first_air[2] = {};    // the first spot he was in the air
        uint16_t facing = 0;        // his facing as he stepped off
        bool caught = false;        // he has hung since he was last on the ground
        bool nothing_to_hold = false; // the edge he walked off wasn't over a real drop (below)
        bool opened = false;        // the search was opened up in this fall
        bool jumped = false;        // this frame: coming down from a jump
        bool position_known = false; // where he was in the last frame of a jump, and how he moved since
        float position[2] = {};
        float moved[2] = {};
    } fall;

    float real(uint8_t* rdram, int32_t address) {
        const int32_t bits = MEM_W(0, (gpr)address);
        float value;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }

    void set_real(uint8_t* rdram, int32_t address, float value) {
        int32_t bits;
        std::memcpy(&bits, &value, sizeof bits);
        MEM_W(0, (gpr)address) = bits;
    }

    uint16_t animation(uint8_t* rdram) {
        return (uint16_t)((uint32_t)MEM_W(0, (gpr)(player + 0x84)) >> 16);
    }

    // Opened up (the mask cleared above), the search only takes edges of flat ground: a real ledge's top
    // (a beam, a platform, a cliff's top) is flat, while the sides of a ramp or a staircase are slanted
    // and he hung from them. The game's own grab spots keep its own limit.
    bool opened_search = false;
    constexpr float flat_ground = 0.97f; // the ground's normal's upward part (about 14 degrees of slope)

    constexpr uint16_t climbing_animation = 0x40, hopping_animation = 0xEA, falling_animation = 0x38;
    constexpr int32_t stuck_after = 48;    // area timer ticks (60 a second) in those animations
    constexpr float stuck_sink = 40.0f;    // this far below the highest he was in them
    struct Hold {
        bool on = false;
        int32_t since = 0;
        float highest = 0.0f;
        bool release_ready = false; // B has been released during this hold
        bool edge_seen = false;     // the edge he holds is one that can be checked (below)
        int edge_gone = 0;          // for how many frames it hasn't been there
    } hold;

    constexpr float pi = 3.14159265f;

    void stop(uint8_t* rdram) {
        MEM_W(0, (gpr)(player + 0x3C)) = 0;
        MEM_W(0, (gpr)(player + 0x44)) = 0;
        MEM_W(0, (gpr)(player + 0x1F4)) = 0;
    }

    // The ground heights are asked in the middle of his own collision, whose results are kept.
    struct KeepResults {
        static constexpr int32_t from = (int32_t)0x800CBD80, words = 0x80 / 4;
        uint8_t* rdram;
        int32_t kept[words];
        explicit KeepResults(uint8_t* r) : rdram(r) {
            for (int i = 0; i < words; i++) kept[i] = MEM_W(4 * i, (gpr)from);
        }
        ~KeepResults() {
            for (int i = 0; i < words; i++) MEM_W(4 * i, (gpr)from) = kept[i];
        }
    };

    // He hangs 79 below a top just ahead of him: whether it's (still) there.
    constexpr float hands_above = 79.0f, hands_off_by = 22.0f;
    constexpr int gone_after = 3; // frames
    bool edge_at_hands(uint8_t* rdram, recomp_context* ctx, bool debug) {
        const KeepResults keep(rdram);
        const float x = real(rdram, player + 0x14), y = real(rdram, player + 0x18), z = real(rdram, player + 0x1C);
        const float facing = (float)(uint16_t)MEM_HU(0, (gpr)(player + 0x76)) * 2.0f * pi / 65536.0f;
        for (float d = 10.0f; d <= 50.0f; d += 8.0f) {
            const float top = conker::ground_height(rdram, ctx, x + std::cos(facing) * d, y + 170.0f, z - std::sin(facing) * d);
            if (debug) std::printf(" %.0f:%.0f", d, top - y);
            if (std::fabs(top - y - hands_above) <= hands_off_by) {
                return true;
            }
        }
        return false;
    }
}

extern "C" void func_1505E650(uint8_t* rdram, recomp_context* ctx); // the game: set an object's animation

// Each frame, at its end (testing.cpp's frame hook): B releases a hang immediately;
// the safety net also releases a hold that has slid down the wall.
extern "C" void conker_ledge_grab_watchdog(uint8_t* rdram, recomp_context* ctx) {
    const uint16_t anim = animation(rdram);
    const bool holding = anim == hanging_animation || anim == climbing_animation || anim == hopping_animation;
    if (!holding) {
        hold.on = false;
        return;
    }
    // Also with the setting off: the game's own holds are left hanging in the air just the same. Only the rest is the setting's.
    const bool ours = conker::qol::ledge_grab();
    constexpr uint16_t button_b = 0x4000;
    const bool b_down = (conker::qol::get_player_buttons() & button_b) != 0;
    const int32_t timer = MEM_W(0, (gpr)(int32_t)0x800E0A90);
    const float y = real(rdram, player + 0x18);
    if (!hold.on || timer < hold.since) {
        hold = { true, timer, y };
    }
    static const bool debug = std::getenv("CONKER_GRAB_DEBUG") != nullptr;
    if (debug && timer % 15 == 0) {
        std::printf("[hold] %.2fs anim %02X flags %02X at %.1f %.1f %.1f facing %04X ground %.1f vy %.1f\n", conker::testing::game_seconds(), anim, (uint32_t)MEM_W(0, (gpr)(player + 0x100)) >> 24,
            real(rdram, player + 0x14), y, real(rdram, player + 0x1C), (uint16_t)MEM_HU(0, (gpr)(player + 0x76)), real(rdram, player + 0x180), real(rdram, player + 0x20));
        std::printf("[tops]"); edge_at_hands(rdram, ctx, true); std::printf("\n");
    }
    bool nothing_held = false;
    if (anim == hanging_animation) {
        if (edge_at_hands(rdram, ctx, false)) {
            hold.edge_seen = true;
            hold.edge_gone = 0;
        } else if (hold.edge_seen) {
            nothing_held = ++hold.edge_gone >= gone_after;
        }
    }
    // Require a fresh press after hanging, not an attack held while catching the edge.
    // Climbing and hopping keep their original controls.
    const bool release_pressed = ours && anim == hanging_animation && hold.release_ready && b_down;
    hold.release_ready = anim == hanging_animation && !b_down;
    hold.highest = std::max(hold.highest, y);
    if (!release_pressed && !nothing_held && (!ours || timer - hold.since < stuck_after || hold.highest - y < stuck_sink)) {
        return;
    }
    // Let go: the falling animation, in the air as when walking off, no speed left over.
    recomp_context c = *ctx;
    c.r29 = ctx->r29 - 0x40;
    MEM_W(0x10, c.r29) = 0;
    MEM_W(0x14, c.r29) = 0;
    MEM_W(0x18, c.r29) = 0;
    c.r4 = player; c.r5 = falling_animation; c.r6 = 0x3F800000; c.r7 = 0; // 1.0f, 0.0f
    func_1505E650(rdram, &c);
    MEM_B(0x100, (gpr)player) = 0x11;
    set_real(rdram, player + 0x20, 0.0f);
    set_real(rdram, player + 0x24, walking_gravity);
    set_real(rdram, player + 0x1CC, y); // a fall from here, not from the ledge
    fall.caught = true;
    hold.on = false;
    if (nothing_held) {
        if (debug) std::printf("[grab] %.2fs let go: the edge he held is gone\n", conker::testing::game_seconds());
    } else if (!release_pressed) {
        std::printf("[grab] safety net: let go after sliding %.0f below the hold (animation %02X)\n", hold.highest - y, anim);
    }
}

// func_150AC3E4 before 0x150AC474: $t0 is the mask about to be stored, $a3 the object falling.
// It runs every frame for Conker (several times: once per collision layer), on the ground too.
extern "C" void conker_ledge_grab_mask(uint8_t* rdram, recomp_context* ctx) {
    static const bool debug = std::getenv("CONKER_GRAB_DEBUG") != nullptr;
    if (debug && (int32_t)ctx->r7 == player) {
        std::printf("[grab] %.2fs search: flags %02X gravity %.2f from %.1f ground %.1f at %.1f %.1f %.1f anim %02X caught %d\n", conker::testing::game_seconds(),
            (uint32_t)MEM_W(0, (gpr)(player + 0x100)) >> 24, real(rdram, player + 0x24), real(rdram, player + 0x1CC), real(rdram, player + 0x180),
            real(rdram, player + 0x14), real(rdram, player + 0x18), real(rdram, player + 0x1C), animation(rdram), (int)fall.caught);
    }
    opened_search = false;
    if ((int32_t)ctx->r7 != player) {
        return;
    }
    fall.walked_off = false;
    fall.jumped = false;
    const uint8_t flags = (uint8_t)((uint32_t)MEM_W(0, (gpr)(player + 0x100)) >> 24);
    const float x = real(rdram, player + 0x14), z = real(rdram, player + 0x1C);
    if (flags == 0x01) { // on the ground
        fall.grounded_seen = true;
        fall.last_ground[0] = x;
        fall.last_ground[1] = z;
        fall.first_air_seen = false;
        fall.caught = false;
        fall.nothing_to_hold = false;
        fall.opened = false;
        fall.position_known = false;
        fall.moved[0] = fall.moved[1] = 0.0f;
        fall.facing = (uint16_t)MEM_HU(0, (gpr)(player + 0x76));
        return;
    }
    if (animation(rdram) == hanging_animation) {
        fall.caught = true;
    }
    if (!conker::qol::ledge_grab() || fall.caught) {
        return;
    }
    const float vertical_speed = real(rdram, player + 0x20);
    // Coming down from a jump (0x00; the tail spin too): any edge level with his hands. Clearing the
    // edge, he lands on top as usual; just short of it, he catches it. Not on the way up (+0x20, his
    // vertical speed, above zero), and low steps never come level with his hands.
    static const bool any_fall = std::getenv("CONKER_TEST_GRAB_JUMP") != nullptr; // testing: any fall counts as one
    if ((flags == 0x00 || (any_fall && (flags == 0x10 || flags == 0x11))) && vertical_speed < 0.0f) {
        fall.jumped = true;
        if (fall.position_known && (x != fall.position[0] || z != fall.position[1])) {
            fall.moved[0] = x - fall.position[0];
            fall.moved[1] = z - fall.position[1];
        }
        fall.position_known = true;
        fall.position[0] = x;
        fall.position[1] = z;
        ctx->r8 = 0;
        opened_search = true;
        fall.opened = true;
        return;
    }
    // Walked off: 0x11 as he steps off, 0x10 once the fall goes on (a moment in, which can be before
    // his hands reach the edge's height, on a slow step off); 0x10 is also hanging, which doesn't move
    // down. Not 0x12: letting go of an edge (pushing away).
    const bool walked_off = flags == 0x11 || (flags == 0x10 && vertical_speed < 0.0f);
    if (!walked_off || real(rdram, player + 0x24) != walking_gravity) {
        return;
    }
    // How far below where he fell from (+0x1CC) the ground under him is (+0x180).
    if (real(rdram, player + 0x1CC) - real(rdram, player + 0x180) <= high_enough) {
        return;
    }
    ctx->r8 = 0; // every ground edge may be grabbed
    opened_search = true;
    fall.opened = true;
    fall.walked_off = fall.grounded_seen;
    if (!fall.first_air_seen) {
        fall.first_air_seen = true;
        fall.first_air[0] = x;
        fall.first_air[1] = z;
    }
    // The first part of the fall: no more forward speed (+0x3C, +0x44, +0x1F4: what moved him on).
    if (real(rdram, player + 0x1CC) - real(rdram, player + 0x18) < reach_fall) {
        const int32_t zero = 0;
        MEM_W(0, (gpr)(player + 0x3C)) = zero;
        MEM_W(0, (gpr)(player + 0x44)) = zero;
        MEM_W(0, (gpr)(player + 0x1F4)) = zero;
    }
}

namespace {
    // Turns the found angle around if the game would turn him to face away from (tx, tz), the way to
    // the edge (above). A facing f looks along (cos f, -sin f); the game faces him the heading (+0x40)
    // + the found angle + 90 degrees.
    void face_the_edge(uint8_t* rdram, float tx, float tz, float shortest, bool debug) {
        const float length = std::sqrt(tx * tx + tz * tz);
        if (length < shortest) {
            return; // too close to tell
        }
        const float angle = real(rdram, found_angle_b);
        const float facing = (real(rdram, player + 0x40) + angle + 90.0f) * pi / 180.0f;
        if ((std::cos(facing) * tx - std::sin(facing) * tz) / length > -0.5f) {
            return; // facing it, or near enough
        }
        set_real(rdram, found_angle_b, angle >= 180.0f ? angle - 180.0f : angle + 180.0f);
        if (debug) {
            std::printf("[grab] turned around to face the edge (angle %.1f)\n", angle);
        }
    }
}

namespace {
    constexpr float hands_window[2] = { 58.0f, 100.0f }; // how far above him a top may be for his hands to be level with it (a frame's fall is up to 30)
    constexpr float reach_ahead = 44.0f;   // the furthest its edge may be (he stops against a wall about 25 from it)
    constexpr float flat_within = 4.0f;    // how much its height may vary
    constexpr float hang_from_edge = 9.0f; // where he hangs, out from it
    constexpr float square_width = 14.0f;  // how far to either side it's measured
    constexpr float squarest = 0.9f;       // the most it may slant across the way he faces (about 40 degrees)

    // An edge the search found in a jump: only with a real drop under him, and not one he's moving away from.
    bool worth_holding(uint8_t* rdram, recomp_context* ctx, float top, bool debug) {
        if (top - real(rdram, player + 0x180) < drop_under_hang) {
            if (debug) std::printf("[grab] found: not taken, the ground is just under him (top %.1f, ground %.1f)\n", top, real(rdram, player + 0x180));
            return false;
        }
        const float moved = std::hypot(fall.moved[0], fall.moved[1]);
        if (moved < 2.0f) {
            return true;
        }
        // Which way the edge is: where the ground around him is as high as it.
        const KeepResults keep(rdram);
        const float x = real(rdram, player + 0x14), z = real(rdram, player + 0x1C);
        float to[2] = {};
        for (int i = 0; i < 8; i++) {
            const float a = (float)i * pi / 4.0f, dx = std::cos(a), dz = std::sin(a);
            if (std::fabs(conker::ground_height(rdram, ctx, x + dx * 28.0f, top + 40.0f, z + dz * 28.0f) - top) < 12.0f) {
                to[0] += dx;
                to[1] += dz;
            }
        }
        const float length = std::hypot(to[0], to[1]);
        if (length > 0.5f && to[0] * fall.moved[0] + to[1] * fall.moved[1] < -0.3f * length * moved) {
            if (debug) std::printf("[grab] found: not taken, he's moving away from it\n");
            return false;
        }
        return true;
    }

    struct Ahead {
        float top, distance, dx, dz;
    };

    // An edge ahead of him, his hands level with its top.
    bool look_ahead(uint8_t* rdram, recomp_context* ctx, Ahead& found, bool debug) {
        const KeepResults keep(rdram);
        const float x = real(rdram, player + 0x14), y = real(rdram, player + 0x18), z = real(rdram, player + 0x1C);
        const float facing = (float)(uint16_t)MEM_HU(0, (gpr)(player + 0x76)) * 2.0f * pi / 65536.0f;
        const float dx = std::cos(facing), dz = -std::sin(facing);
        const auto level = [&](float top) { return top > y + hands_window[0] && top < y + hands_window[1]; };
        // The height ahead and to the side; from above his head, so a low ceiling's top doesn't count.
        const auto height = [&](float ahead, float side) {
            return conker::ground_height(rdram, ctx, x + dx * ahead - dz * side, y + 170.0f, z + dz * ahead + dx * side);
        };
        // How far the edge is on a line ahead, to within a unit; negative: there's none.
        const auto edge = [&](float side, float& top) {
            float before = 0.0f, past = -1.0f;
            for (float d = 11.0f; d <= reach_ahead + square_width; d += 11.0f) {
                const float h = height(d, side);
                if (level(h)) {
                    top = h;
                    past = d;
                    break;
                }
                before = d;
            }
            if (past < 0.0f) {
                return -1.0f;
            }
            while (past - before > 1.0f) {
                const float middle = (before + past) * 0.5f;
                (level(height(middle, side)) ? past : before) = middle;
            }
            return past;
        };
        float top = 0.0f, top_left = 0.0f, top_right = 0.0f;
        const float distance = edge(0.0f, top);
        if (distance < 0.0f || distance > reach_ahead) {
            return false;
        }
        if (top - real(rdram, player + 0x180) < drop_under_hang || std::fabs(height(distance + 12.0f, 0.0f) - top) > flat_within) {
            if (debug) std::printf("[grab] ahead: not taken, top %.1f ground under him %.1f\n", top, real(rdram, player + 0x180));
            return false;
        }
        const float left = edge(-square_width, top_left), right = edge(square_width, top_right);
        const float slant = (right - left) / (2.0f * square_width);
        if (left < 0.0f || right < 0.0f || std::fabs(slant) > squarest || std::fabs(top_left - top) > flat_within || std::fabs(top_right - top) > flat_within) {
            if (debug) std::printf("[grab] ahead: not taken, a corner or a slope (%.1f %.1f %.1f)\n", left, distance, right);
            return false;
        }
        // Square to it: the edge runs along (side, ahead) = (1, slant).
        const float length = std::sqrt(1.0f + slant * slant);
        const float ahead = 1.0f / length, side = -slant / length;
        found = { top, distance, dx * ahead - dz * side, dz * ahead + dx * side };
        return true;
    }
}

// func_1504CB98 at 0x15050ACC, about to read the grab search's results: walked off an object (a
// crate, a box) the search can't see, the edge he crossed is handed over once his hands reach it.
extern "C" void conker_ledge_grab_found(uint8_t* rdram, recomp_context* ctx) {
    static const bool debug = std::getenv("CONKER_GRAB_DEBUG") != nullptr;
    if ((int32_t)ctx->r16 != player) {
        return;
    }
    if (debug) {
        std::printf("[grab] %.2fs check: edge %.1f / %.1f, y %.1f\n", conker::testing::game_seconds(),
            real(rdram, found_edge_a), real(rdram, found_edge_b), real(rdram, player + 0x18));
    }
    if (!conker::qol::ledge_grab() || fall.caught || !fall.opened) {
        return;
    }
    const float result = real(rdram, found_edge_b) != none_found ? real(rdram, found_edge_b) : real(rdram, found_edge_a);
    if (fall.jumped && result != none_found && !worth_holding(rdram, ctx, result + hang_result_below_top, debug)) {
        set_real(rdram, found_edge_a, none_found);
        set_real(rdram, found_edge_b, none_found);
        return;
    }
    if (real(rdram, found_edge_b) != none_found) {
        // The search found an edge: the game's own hang, facing the edge (above).
        if (fall.walked_off && fall.first_air_seen) {
            face_the_edge(rdram, fall.last_ground[0] - fall.first_air[0], fall.last_ground[1] - fall.first_air[1], 0.5f, debug);
        } else {
            const float to[2] = { real(rdram, found_x) - real(rdram, player + 0x14), real(rdram, found_z) - real(rdram, player + 0x1C) };
            face_the_edge(rdram, to[0], to[1], 4.0f, debug);
            stop(rdram);
        }
        return;
    }
    if (real(rdram, found_edge_a) != none_found) {
        if (fall.jumped) {
            stop(rdram);
        }
        return; // the search found an edge: the game's own
    }
    if (!fall.walked_off) {
        Ahead ahead;
        if (!fall.jumped || !look_ahead(rdram, ctx, ahead, debug)) {
            return;
        }
        const float x = real(rdram, player + 0x14), z = real(rdram, player + 0x1C);
        const float facing = (float)(uint16_t)MEM_HU(0, (gpr)(player + 0x76)) * 2.0f * pi / 65536.0f;
        set_real(rdram, found_edge_b, ahead.top - hang_result_below_top);
        set_real(rdram, found_angle_b, std::atan2(-ahead.dz, ahead.dx) * 180.0f / pi - 90.0f - real(rdram, player + 0x40));
        set_real(rdram, found_x, x + std::cos(facing) * ahead.distance - ahead.dx * hang_from_edge);
        set_real(rdram, found_z, z - std::sin(facing) * ahead.distance - ahead.dz * hang_from_edge);
        stop(rdram);
        if (debug) {
            std::printf("[grab] %.2fs caught the edge ahead: top %.1f, %.1f away, he's at %.1f, ground %.1f\n", conker::testing::game_seconds(), ahead.top, ahead.distance,
                real(rdram, player + 0x18), real(rdram, player + 0x180));
        }
        return;
    }
    if (!fall.first_air_seen || fall.nothing_to_hold) {
        return;
    }
    const float top = real(rdram, player + 0x1CC);
    if (real(rdram, player + 0x18) > top - hands_reach_below_top) {
        return; // his hands aren't down to it yet
    }
    // Which way he went: from the last spot he stood on to the first he was in the air.
    float dx = fall.first_air[0] - fall.last_ground[0], dz = fall.first_air[1] - fall.last_ground[1];
    const float step = std::sqrt(dx * dx + dz * dz);
    if (step < 0.5f) {
        return;
    }
    dx /= step;
    dz /= step;
    // Only where there's a real drop under him (above): stepping off a slope that steepens, he used to
    // hang against it with the ground just under his feet.
    {
        const float room_below = top - real(rdram, player + 0x180);
        if (debug) {
            std::printf("[grab] edge he walked off: %.1f from its top down to the ground under him\n", room_below);
        }
        if (room_below < drop_under_hang) {
            fall.nothing_to_hold = true;
            return;
        }
    }
    // Facing back toward the edge: his facing as he stepped off, turned around. The game turns him to
    // his heading (+0x40, degrees) + the found angle + 90 degrees, in 256ths of a turn (the extra half
    // step keeps its rounding down from landing one short).
    const uint16_t facing = (uint16_t)(fall.facing + 0x8000);
    const float angle = ((facing >> 8) + 0.5f) * 1.40625f - 90.0f - real(rdram, player + 0x40);
    set_real(rdram, found_edge_b, top - hang_result_below_top);
    set_real(rdram, found_angle_b, angle);
    set_real(rdram, found_x, fall.last_ground[0] + dx * hang_from_last_ground);
    set_real(rdram, found_z, fall.last_ground[1] + dz * hang_from_last_ground);
    face_the_edge(rdram, -dx, -dz, 0.5f, debug);
    if (debug) {
        std::printf("[grab] handed over the edge he walked off: top %.1f step %.1f facing %04X\n", top, step, facing);
    }
}

// func_150AC480 (the search, for each ground triangle near him) at 0x150AC53C, about to drop the
// triangle if its slope (the normal's upward part, $f1) is no more than the limit ($f2): opened up,
// only flat ground (above).
extern "C" void conker_ledge_grab_flatness(uint8_t* rdram, recomp_context* ctx) {
    if (opened_search && ctx->f2.fl < flat_ground) {
        ctx->f2.fl = flat_ground;
    }
}
