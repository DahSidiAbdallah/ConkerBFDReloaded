// From CBFD-Recompiled (Copyright (c) 2026 Sean Ciaschi, MIT License; see
// recomp/THIRD_PARTY_LICENSE), used unchanged except for this note and its Mouse: Turn the Camera
// switch, now part of our Free Camera option (settings.cpp).
// Gyro and mouse aiming in the look mode (hold R, look around with the stick), and a choice of
// smooth or direct response for each of the stick, the mouse and gyro.
//
// func_15120158 runs the look mode once a frame. The stick moves a target yaw and pitch, in
// degrees ($t0 + 0x34 and + 0x38; yaw grows to the left and isn't wrapped), then the pitch target
// is clamped to limits that depend on what Conker is doing (0x15120B44 to 0x15120D28), and then a
// spring (func_15049688) eases the current angles ($s0 + 0x37C yaw, $t0 + 0x3C pitch) toward the
// targets, keeping their velocities in $t0 + 0x18 and + 0x1C. Everything the camera is built from
// is copied from the current angles after that.
//
// Hooks (conker.toml):
//   conker_look_stick_yaw_a/_b and conker_look_stick_pitch, where the stick's turn is stored into
//     the targets (0x15120A14, 0x15120A44, 0x15120A98): each can turn its axis around. The game's
//     stick has X normal and Y inverted (up looks down).
//   conker_look_targets, before the clamp: the mouse and gyro turn the targets, so the game's own
//     limits apply to them just as they do to the stick.
//   conker_look_currents, after the springs (L_15120E8C, where both of their branches meet): for
//     an input set to Direct, the current angles take its movement in the same frame instead of
//     being eased toward it.
//   conker_look_yaw_from_facing(_scaled), where some states work the yaw target out each frame from
//     Conker's facing less an aiming angle the stick turns: the mouse and gyro turn that angle too.
//   conker_aim_stick, in the second aiming mode (func_15126378: the sniper scope, the magnum,
//     throwables): the stick's invert, and the mouse and gyro, scaled by the zoom.
// The mouse and gyro are player 1's only: in multiplayer both modes run for each player's camera.

#include <algorithm>
#include <vector>
#include <chrono>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>

#include "recomp.h"

#include "conker.hpp"

#if defined(CONKER_RT64)
#include "recompinput/input_state.h"
#include "recompui/config.h"
#include "util/steam_deck.h"
#endif

namespace {
    // Field offsets (see above).
    constexpr int32_t target_yaw = 0x34, target_pitch = 0x38;      // $t0
    constexpr int32_t yaw_velocity = 0x18, pitch_velocity = 0x1C;  // $t0
    constexpr int32_t current_yaw = 0x37C;                         // $s0
    constexpr int32_t current_pitch = 0x3C;                        // $t0

    // Degrees per pixel of mouse movement at 100% mouse sensitivity.
    constexpr float mouse_degrees_per_pixel = 0.1f;
    // recompinput's gyro delta isn't an angle: it adds up the controller's angular velocity
    // (degrees per second) once per sensor event, without the time between events, so a frame's
    // worth depends on the controller's report rate. Tuned by feel, not derived.
    constexpr float gyro_scale = 1.0f / 60.0f;

    float read_float(uint8_t* rdram, gpr base, int32_t offset) {
        uint32_t word = (uint32_t)MEM_W(offset, base);
        float value;
        std::memcpy(&value, &word, sizeof(value));
        return value;
    }

    void write_float(uint8_t* rdram, gpr base, int32_t offset, float value) {
        uint32_t word;
        std::memcpy(&word, &value, sizeof(word));
        MEM_W(offset, base) = (int32_t)word;
    }

    // Each input poll's mouse and gyro movement, queued so the look mode takes one poll's worth a
    // frame. Measured in the look mode: 30 polls and 30 look updates a second, but on different
    // threads (the game's controller thread polls), so two polls sometimes land between two
    // updates and none before the next. recompinput keeps only the latest poll's movement, and
    // taking that once per update left some frames still and lost others: the view hitched.
    // Queued, nothing is lost, and a second poll waits a frame instead of doubling one. Outside
    // the look mode nothing takes from the queue, so the oldest is dropped past two, rather than
    // saved up and turned into a jump when R is pressed.
    struct Movement {
        float mouse_x, mouse_y, gyro_x, gyro_y;
    };
    std::mutex queue_mutex;
    std::deque<Movement> queue;

    // What conker_look_targets did this frame, for conker_look_currents.
    struct Frame {
        bool targets_moved = false;
        float pitch_target_set = 0.0f;  // the pitch target as conker_look_targets left it
        float direct_yaw = 0.0f;        // the part of the turn from inputs set to Direct
        float direct_pitch = 0.0f;
    } frame;

    // Set by conker_look_yaw_from_facing(_scaled) when this frame's look works its yaw out from the
    // way Conker faces less the aiming angle, for conker_look_targets: how many of the aiming angle's
    // 16-bit units turn the view a degree (0 when it doesn't). And the part of a unit not yet taken.
    float aim_units_per_degree = 0.0f;
    float aim_remainder = 0.0f;

    // From CBFD-Recompiled V0.1.6 (MIT): Aiming: Swap Sticks. When each player's camera (by its player,
    // +0x23D) last ran either aiming mode, from the game thread (steady clock ticks), for the input thread
    // (swap_sticks_now): it counts as aiming a little over two game frames after, so a frame the game takes
    // longer over doesn't swap the sticks back for a poll.
    constexpr int aim_players = 4;
    std::atomic<int64_t> last_aim_ticks[aim_players] = {};
    // The aim's yaw for each player's view this frame, from the look mode (conker_look_currents), while swapped.
    float swap_view_yaw[aim_players] = {};
    bool swap_view_yaw_set[aim_players] = {};
    constexpr auto aim_linger = std::chrono::milliseconds(80);
    int camera_player(uint8_t* rdram, gpr camera) {
        const int player = (int)MEM_BU(0x23D, camera);
        return (player < aim_players) ? player : -1;
    }
    // Whether each player's character is in the shotgun's aiming state (0x3B, +0x4 of the camera's +0x3D0), where
    // Z (the laser sight) makes C-Left and C-Right turn the aim, for the input thread (z_turns_aim).
    constexpr uint8_t shotgun_aim_state = 0x3B;
    std::atomic<bool> shotgun_aiming[aim_players] = {};
    void note_aiming(uint8_t* rdram, gpr camera, int player) {
        if (player >= 0 && player < aim_players) {
            last_aim_ticks[player] = std::chrono::steady_clock::now().time_since_epoch().count();
            const gpr character = (gpr)(int32_t)MEM_W(0x3D0, camera);
            shotgun_aiming[player] = (((uint32_t)character & 0xFF000000u) == 0x80000000u) && (MEM_BU(0x4, character) == shotgun_aim_state);
        }
    }

#if defined(CONKER_RT64)
    namespace options {
        const std::string stick_response = "look_stick_response";
        const std::string stick_invert = "look_stick_invert";
        // Ours: how fast the stick aims, and how small pushes of it count.
        const std::string stick_speed = "aim_stick_speed";
        const std::string stick_fine = "aim_stick_fine";
        const std::string mouse_response = "look_mouse_response";
        const std::string gyro_response = "look_gyro_response";
        const std::string mouse_invert = "look_mouse_invert";
        const std::string gyro_invert = "look_gyro_invert";
        const std::string camera_turn_invert = "camera_invert_turning";
        const std::string camera_turn_speed = "camera_turn_speed";
        // Ours (free_camera.cpp, issue #32):
        const std::string camera_turn_response = "camera_turn_response";
        // From CBFD-Recompiled V0.1.5 (same ids, so their settings carry over):
        const std::string camera_fov = "camera_field_of_view_degrees";
        // From CBFD-Recompiled V0.1.6 (same ids):
        const std::string aim_swap_sticks = "aim_swap_sticks";
        const std::string aim_lock_on = "aim_lock_on";
        // Ours (move_shoot.cpp):
        const std::string aim_move_while_shooting = "aim_move_while_shooting";
        const std::string aim_face_camera = "aim_face_camera";
    }

    enum class Response : uint32_t { Smooth, Direct };
    enum class Toggle : uint32_t { Off, On };
    enum class Invert : uint32_t { None, X, Y, Both };

    template <typename T>
    T option(const std::string& id) {
        return static_cast<T>(std::get<uint32_t>(recompui::config::get_general_config().get_option_value(id)));
    }

    // Stick: Aiming Speed, 1 the game's.
    float stick_speed() {
        return (float)(std::get<double>(recompui::config::get_general_config().get_option_value(options::stick_speed)) / 100.0);
    }

    void apply_invert(Invert invert, float& x, float& y) {
        if (invert == Invert::X || invert == Invert::Both) x = -x;
        if (invert == Invert::Y || invert == Invert::Both) y = -y;
    }
#endif
}

#if defined(CONKER_RT64)
// Smooth is every input's default. Known: with Direct (or the stick's Direct, which makes every
// input direct), gyro now and then hitches turning left and right, never up and down; with Smooth
// throughout it doesn't. Not yet traced: input noise the spring hides, or something the game does
// to the yaw alone.
void conker::look_aim::add_options(recomp::config::Config& config) {
    using EnumOptions = const std::vector<recomp::config::ConfigOptionEnumOption>;
    static EnumOptions response = {
        {Response::Smooth, "Smooth", "Smooth"},
        {Response::Direct, "Direct", "Direct"},
    };
    static EnumOptions invert = {
        {Invert::None, "None", "None"},
        {Invert::X, "InvertX", "Invert X"},
        {Invert::Y, "InvertY", "Invert Y"},
        {Invert::Both, "InvertBoth", "Invert Both"},
    };
    const std::string about =
        "<br /><recomp-color primary>Smooth</recomp-color>: the view eases toward where you aim, as in the original game."
        "<br /><recomp-color primary>Direct</recomp-color>: the view follows it exactly, with no easing.";
    static EnumOptions turn_invert = {
        {Invert::None, "None", "None"},
        {Invert::X, "InvertX", "Invert X"},
        {Invert::Y, "InvertY", "Invert Y"},
        {Invert::Both, "InvertBoth", "Invert Both"},
    };

    // Grouped by what they're about, each group's names starting alike: the camera, then aiming with
    // the stick, the mouse and gyro. The sensitivities are RecompFrontend's options (same ids, so
    // saved values carry over), added here instead of by its General tab to sit with their group.
    config.add_enum_option(options::camera_turn_invert, "Camera: Invert Turning",
        "Inverts the camera's left and right turning in single player, with the right stick, the mouse (Free Camera) or C-Left and C-Right. "
        "<recomp-color primary>None</recomp-color> matches the original game. Strafing in multiplayer isn't affected. "
        "Y inverts the Free Camera's tilting up and down.",
        turn_invert, Invert::None);
    config.add_number_option(options::camera_turn_speed, "Camera: Turning Speed",
        "Sets how fast the camera turns left and right in single player, with the right stick or C-Left and C-Right. "
        "Strafing in multiplayer isn't affected.",
        50.0, 300.0, 5.0, 0, true, 100.0);
    config.add_enum_option(options::camera_turn_response, "Camera: Turning Response",
        "How the Free Camera follows the right stick. <recomp-color primary>Smooth</recomp-color> eases the turning in "
        "and out, so it starts and stops gently. <recomp-color primary>Direct</recomp-color> turns at once, as fast as "
        "the stick is pushed, and stops as soon as you let go.",
        response, Response::Smooth);
    config.add_number_option(options::camera_fov, "Camera: Field of View",
        "How wide the normal camera sees, in degrees, as its vertical field of view (the same whatever the aspect ratio). "
        "<recomp-color primary>50</recomp-color> matches the original game (60.6 degrees across at 4:3). More shows more "
        "around Conker, less brings the view in closer; the camera stays as far away. Only the normal camera: R-Look, "
        "aiming (so the scope's zoom), cutscenes and other special cameras stay as the game has them.",
        35.0, 80.0, 1.0, 0, false, 50.0);

    config.add_enum_option(options::stick_response, "Stick: Aiming Response",
        "How the view follows the stick in R-Look (hold R and look around)." + about +
        " This also applies to the mouse and gyro, as the view catches up with the stick at once.",
        response, Response::Smooth);
    config.add_enum_option(options::stick_invert, "Stick: Invert Aiming",
        "Inverts the stick in R-Look (hold R and look around) and in the second aiming mode (e.g. the sniper scope, the magnum, throwables), separately from the mouse and gyro. <recomp-color primary>Invert Y</recomp-color> is the default and matches the original game: pushing the stick up looks down.",
        invert, Invert::Y);

    config.add_number_option(options::stick_speed, "Stick: Aiming Speed",
        "How fast the stick turns your aim, in R-Look and with every weapon. <recomp-color primary>100</recomp-color> matches "
        "the original game.",
        50.0, 200.0, 5.0, 0, true, 100.0);
    static const std::vector<recomp::config::ConfigOptionEnumOption> on_off = {
        { Toggle::Off, "Off", "Off" }, { Toggle::On, "On", "On" },
    };
    config.add_enum_option(options::stick_fine, "Stick: Fine Aiming",
        "Small pushes of the stick aim more slowly, so it's easier to line up a shot, and a full push still turns as fast as "
        "ever. Only while aiming: walking isn't affected."
        "<br /><recomp-color primary>Off</recomp-color>: as in the original.",
        on_off, Toggle::Off);

    config.add_percent_number_option(recompui::config::general::options::mouse_sensitivity, "Mouse: Sensitivity",
        "How fast the mouse turns the camera and aims, in R-Look (hold R and look around) and the second aiming mode "
        "(e.g. the sniper scope). <b>Zero turns mouse control off</b> and leaves the cursor free. "
        "Mouse buttons can be bound to controls with the keyboard's controls.",
        recompui::is_steam_deck() ? 50.0 : 0.0);
    config.add_enum_option(options::mouse_response, "Mouse: Aiming Response",
        "How the view follows the mouse in R-Look (hold R and look around). Needs Mouse: Sensitivity above zero." + about,
        response, Response::Smooth);
    config.add_enum_option(options::mouse_invert, "Mouse: Invert Aiming",
        "Inverts the mouse in R-Look (hold R and look around) and the second aiming mode (e.g. the sniper scope), separately from the stick and gyro. With <recomp-color primary>None</recomp-color>, moving the mouse up looks up; <recomp-color primary>Invert Y</recomp-color> matches the game's stick, where up looks down.",
        invert, Invert::None);

    config.add_percent_number_option(recompui::config::general::options::gyro_sensitivity, "Gyro: Sensitivity",
        "How strongly gyro aims in R-Look (hold R and look around) and the second aiming mode (e.g. the sniper scope), "
        "on controllers that have it. <b>Zero turns gyro off.</b>"
        "<br /><br /><b>To recalibrate gyro, set the controller down on a still, flat surface for 5 seconds.</b>",
        25.0);
    config.add_enum_option(options::gyro_response, "Gyro: Aiming Response",
        "How the view follows gyro in R-Look (hold R and look around). Needs Gyro: Sensitivity above zero." + about,
        response, Response::Smooth);
    config.add_enum_option(options::gyro_invert, "Gyro: Invert Aiming",
        "Inverts gyro in R-Look (hold R and look around) and the second aiming mode (e.g. the sniper scope), separately from the stick and the mouse. With <recomp-color primary>None</recomp-color>, the view turns the way the controller is turned.",
        invert, Invert::None);
    static const std::vector<recomp::config::ConfigOptionEnumOption> toggle = {
        { Toggle::Off, "Off", "Off" }, { Toggle::On, "On", "On" },
    };
    config.add_enum_option(options::aim_swap_sticks, "Aiming: Swap Sticks (experimental)",
        "Aim like a third-person shooter: while you aim (the shotgun, the slingshot, the sniper scope, R-Look...), the "
        "right stick aims and the left stick moves, in single player. Conker keeps facing where you aim and walks the way "
        "you push, sideways and back too (his legs play the walk forward: the game has no sidestep). With the mouse, the "
        "keys bound to the stick (W, A, S, D) move. With the shotgun, holding R alone shows the laser sight, so you can "
        "move with it; holding Z as well, the left stick only moves forward and back, as Z makes C-Left and C-Right turn "
        "the aim. Back to normal once you stop aiming."
        "<br /><recomp-color primary>Off</recomp-color>: as in the original, where the stick aims and the C-buttons move.",
        toggle, Toggle::Off);
    config.add_enum_option(options::aim_lock_on, "Aiming: Lock-On",
        "Whether aiming locks on to enemies, as with the shotgun once the zombies come: the game turns your aim (and the "
        "camera with it) toward one, whatever the stick does. <recomp-color primary>On</recomp-color> is the original. "
        "Off leaves the aim to you.",
        toggle, Toggle::On);
    config.add_enum_option(options::aim_move_while_shooting, "Aiming: Move While Shooting (experimental)",
        "With the shotgun, Conker keeps walking as he fires, in single player, where in the original each shot stopped "
        "him for a second. He still waits as long between shots. With Swap Sticks as well, you aim with the right "
        "stick and move with the left the whole time, twin-stick style. (The shotgun only so far.)"
        "<br /><recomp-color primary>Off</recomp-color>: as in the original.",
        toggle, Toggle::Off);
    config.add_enum_option(options::aim_face_camera, "Aiming: Face Where the Camera Looks (experimental)",
        "With the free camera, aiming a gun (the shotgun, the twin guns) starts the way the camera looks, in single "
        "player: turn the camera to the left and press R, and Conker aims to the left."
        "<br /><recomp-color primary>Off</recomp-color>: as in the original, aiming starts the way Conker faces.",
        toggle, Toggle::Off);
}

bool conker::look_aim::face_camera() {
    return option<Toggle>(options::aim_face_camera) == Toggle::On;
}

bool conker::look_aim::move_while_shooting() {
    return option<Toggle>(options::aim_move_while_shooting) == Toggle::On;
}

// From CBFD-Recompiled V0.1.6 (MIT): Aiming: Lock-On. func_15063A38 turns the aim (+0x12 of $a0's +0x31C, an s16)
// by the stick's X each frame. While +0x84 of that struct is set (an enemy to lock on to: the shotgun's zombies),
// it calls func_150639BC instead, which turns the aim straight toward the target, whatever the stick does. At
// 0x15063A80, $t1 holds that flag, about to be tested: with the setting Off it reads as clear.
// Stick: Aiming Speed: the stick's turn for the frame has just been stored (D_800CC2B2, an s16, $a1), before the
// lock-on replaces it. (At 200% the stick's most, 80 * 200 * 2, still fits.)
extern "C" void conker_aim_lock_on(uint8_t* rdram, recomp_context* ctx) {
    if (const float speed = stick_speed(); speed != 1.0f) {
        const gpr turn = (gpr)(int32_t)0x800CC2B2;
        MEM_H(0, turn) = (int16_t)std::clamp(std::lround(MEM_H(0, turn) * speed), -32000l, 32000l);
    }
    if (option<Toggle>(options::aim_lock_on) == Toggle::Off) {
        ctx->r9 = 0;
    }
}

// From CBFD-Recompiled V0.1.6 (MIT): Aiming: Swap Sticks with the shotgun: holding R alone shows the laser sight,
// and Conker walks with the gun up, as R and Z do. In his state 0x3B (aiming the shotgun), Z held shows the laser
// but also makes C-Left and C-Right turn the aim, so he can't strafe with it; R alone aims while he walks and
// strafes, without it. With R and Z: +0x8A of his +0x31C has 0x20 (the laser's sound and light); D_800CC2B0 is
// set (func_15019130 runs the laser's update only while it is); +0x1B4 of +0x31C has 4 (the beam's update); and he
// walks with 0x31B, which keeps the gun up, where R alone's walk is 0x224.
namespace {
    // Player 1 aiming with R and not Z, the sticks swapped (single player: D_800CC290 is theirs).
    bool shotgun_laser_on_r(uint8_t* rdram) {
        if (!conker::look_aim::swap_sticks_now(0)) {
            return false;
        }
        const uint32_t held = (uint32_t)MEM_W(0, (gpr)(int32_t)0x800CC290);
        return (held & 0x10) && !(held & 0x2000);
    }

    void show_shotgun_laser(uint8_t* rdram, gpr conker) {
        if (!shotgun_laser_on_r(rdram)) {
            return;
        }
        const gpr state = (gpr)(int32_t)MEM_W(0x31C, conker);
        MEM_B(0x8A, state) = (int8_t)(MEM_BU(0x8A, state) | 0x20);
        MEM_B(0, (gpr)(int32_t)0x800CC2B0) = 1;
        MEM_B(0x1B4, state) = (int8_t)(MEM_BU(0x1B4, state) | 4);
    }
}

// After R alone's movement in the shotgun's state (func_15063E84 returned, at 0x15069028; $s0 Conker).
extern "C" void conker_shotgun_laser(uint8_t* rdram, recomp_context* ctx) {
    show_shotgun_laser(rdram, ctx->r16);
}

// R alone's walk, picked in func_15064B94 ($v1 at 0x150651FC): 0x224 becomes R and Z's 0x31B.
extern "C" void conker_shotgun_laser_walk(uint8_t* rdram, recomp_context* ctx) {
    if (shotgun_laser_on_r(rdram) && (uint32_t)ctx->r3 == 0x224) {
        ctx->r3 = 0x31B;
    }
}

// From CBFD-Recompiled V0.1.6 (MIT): the view looks the way the aim does while the sticks are swapped.
// func_1512C490 (building the view) has just copied the look-at point and the eye into the view's (+0x2E0, and
// +0x2EC from +0x2F8; $s0 the camera, before 0x1512C640). Walking with the left stick, the line between them
// swung and the view turned with the stick: the look-at point is turned about the eye to the aim's direction
// across the ground (the view's yaw is 270 degrees less the look mode's, +0x37C). Its distance and height stay.
extern "C" void conker_look_view(uint8_t* rdram, recomp_context* ctx) {
    const gpr camera = ctx->r16;
    const int player = camera_player(rdram, camera);
    if (!conker::look_aim::swap_sticks_now(player)) {
        return;
    }
    const float ex = read_float(rdram, camera, 0x2F8), ez = read_float(rdram, camera, 0x300);
    const float dx = read_float(rdram, camera, 0x2E0) - ex, dz = read_float(rdram, camera, 0x2E8) - ez;
    const float across = std::sqrt(dx * dx + dz * dz);
    if (across < 1.0f) {
        return;
    }
    constexpr float degrees_to_radians = 3.14159265358979f / 180.0f;
    const float aim_yaw = swap_view_yaw_set[player] ? swap_view_yaw[player] : read_float(rdram, camera, current_yaw);
    swap_view_yaw_set[player] = false;
    const float yaw = (270.0f - aim_yaw) * degrees_to_radians;
    write_float(rdram, camera, 0x2E0, ex + std::cos(yaw) * across);
    write_float(rdram, camera, 0x2E8, ez + std::sin(yaw) * across);
}

bool conker::look_aim::swap_sticks_now(int player) {
    if (option<Toggle>(options::aim_swap_sticks) != Toggle::On || !recompinput::players::is_single_player_mode()) {
        return false;
    }
    if (player < 0 || player >= aim_players) {
        return false;
    }
    const int64_t since = std::chrono::steady_clock::now().time_since_epoch().count() - last_aim_ticks[player].load();
    return since >= 0 && std::chrono::steady_clock::duration(since) < aim_linger;
}

// Stick: Fine Aiming (frontend.cpp's get_input): while the player aims, their stick's push (0 to 1) is bent so the
// first half of it turns slowly; its direction and the full push are the same.
void conker::look_aim::shape_stick(int player, float* x, float* y) {
    if (player < 0 || player >= aim_players || option<Toggle>(options::stick_fine) != Toggle::On) {
        return;
    }
    const int64_t since = std::chrono::steady_clock::now().time_since_epoch().count() - last_aim_ticks[player].load();
    if (since < 0 || std::chrono::steady_clock::duration(since) >= aim_linger) {
        return;
    }
    const float push = std::min(std::sqrt(*x * *x + *y * *y), 1.0f);
    const float scale = 0.45f + 0.55f * push * push;
    *x *= scale;
    *y *= scale;
}

bool conker::look_aim::z_turns_aim(int player) {
    return (player >= 0) && (player < aim_players) && shotgun_aiming[player].load();
}
#endif

void conker::look_aim::on_input_poll() {
#if defined(CONKER_RT64)
    Movement m;
    recompinput::get_mouse_deltas(&m.mouse_x, &m.mouse_y);
    recompinput::get_gyro_deltas(0, &m.gyro_x, &m.gyro_y);
    std::lock_guard lock{queue_mutex};
    queue.push_back(m);
    while (queue.size() > 2) {
        queue.pop_front();
    }
#endif
}

#if defined(CONKER_RT64)
namespace {
    // The game's own stick is Invert Y, so X turns around when the setting has X, and Y when the
    // setting lacks it.
    bool turn_stick_x() {
        const Invert invert = option<Invert>(options::stick_invert);
        return invert == Invert::X || invert == Invert::Both;
    }
    bool turn_stick_y() {
        const Invert invert = option<Invert>(options::stick_invert);
        return invert == Invert::None || invert == Invert::X;
    }
}
#endif

// The stick's yaw: target - stick x * scale, stored at 0x15120A14 (one state, which then goes on
// through the next one too) and at 0x15120A44 (every state). Turned around, it's a +.
extern "C" void conker_look_stick_yaw_a(uint8_t* rdram, recomp_context* ctx) {
#if defined(CONKER_RT64)
    const float turn = ctx->f18.fl * stick_speed();  // 0x15120A10: sub.s $f6, $f8, $f18
    ctx->f6.fl = turn_stick_x() ? ctx->f8.fl + turn : ctx->f8.fl - turn;
#endif
}

extern "C" void conker_look_stick_yaw_b(uint8_t* rdram, recomp_context* ctx) {
#if defined(CONKER_RT64)
    const float turn = ctx->f10.fl * stick_speed();  // 0x15120A40: sub.s $f18, $f4, $f10
    ctx->f18.fl = turn_stick_x() ? ctx->f4.fl + turn : ctx->f4.fl - turn;
#endif
}

// The stick's pitch: target + stick y * scale, stored at 0x15120A98. Turned around, it's a -.
extern "C" void conker_look_stick_pitch(uint8_t* rdram, recomp_context* ctx) {
#if defined(CONKER_RT64)
    const float turn = ctx->f8.fl * stick_speed();  // 0x15120A94: add.s $f10, $f6, $f8
    ctx->f10.fl = turn_stick_y() ? ctx->f6.fl - turn : ctx->f6.fl + turn;
#endif
}

// Camera: Invert Turning. At 0x1512D3F0 func_1512D390 ($s0 the camera) has just stored the
// C-buttons' turn direction, 1 (C-Right) or -1 (C-Left), at + 0x6B0.
extern "C" void conker_camera_turn_invert(uint8_t* rdram, recomp_context* ctx) {
#if defined(CONKER_RT64)
    const Invert invert = option<Invert>(options::camera_turn_invert);
    if (invert == Invert::X || invert == Invert::Both) {
        MEM_W(0x6B0, ctx->r16) = -MEM_W(0x6B0, ctx->r16);
    }
#endif
}

#if defined(CONKER_RT64)
namespace {
    float camera_turn_speed() {
        return (float)(std::get<double>(recompui::config::get_general_config().get_option_value(options::camera_turn_speed)) / 100.0);
    }
}
#endif

// Camera: Turning Speed. The frame's turn, about to be passed to func_1508EF80: in $f18 while
// C-Left or C-Right is held (0x1512D4C4), in $f4 while the turn glides to a stop (0x1512D53C).
// Only the turn applied is scaled, not the speed the game keeps, so it eases in and out as before.
extern "C" void conker_camera_turn_speed_held(uint8_t* rdram, recomp_context* ctx) {
#if defined(CONKER_RT64)
    ctx->f18.fl *= camera_turn_speed();
#endif
}

extern "C" void conker_camera_turn_speed_released(uint8_t* rdram, recomp_context* ctx) {
#if defined(CONKER_RT64)
    ctx->f4.fl *= camera_turn_speed();
#endif
}

#if defined(CONKER_RT64)
namespace {
    // The mouse and keyboard are player 1's. The camera (struct108, the look mode's and the second
    // aiming mode's $s0) keeps its index into the cameras (D_800BE628) at + 0x23D, 0 for player 1;
    // in multiplayer the aiming code runs for each player's camera in turn.
    bool is_player_one(uint8_t* rdram, gpr camera) {
        return MEM_BU(0x23D, camera) == 0;
    }

    // One poll's mouse and gyro movement as a turn of the view, in degrees: the yaw grows to the left
    // and the pitch downward (see conker_look_targets). False if there was none.
    bool take_movement(float& mouse_yaw, float& mouse_pitch, float& gyro_yaw, float& gyro_pitch) {
        Movement m;
        {
            std::lock_guard lock{queue_mutex};
            if (queue.empty()) {
                return false;
            }
            m = queue.front();
            queue.pop_front();
        }
        mouse_yaw = -m.mouse_x * mouse_degrees_per_pixel;
        mouse_pitch = m.mouse_y * mouse_degrees_per_pixel;
        gyro_yaw = m.gyro_y * gyro_scale;
        gyro_pitch = -m.gyro_x * gyro_scale;
        apply_invert(option<Invert>(options::mouse_invert), mouse_yaw, mouse_pitch);
        apply_invert(option<Invert>(options::gyro_invert), gyro_yaw, gyro_pitch);
        return true;
    }
}
#endif

// The second aiming mode's stick (func_15126378, at 0x15126EA0; $s0 is the camera): the yaw's turn in
// $f14 is about to be subtracted and the pitch's in $f12 added, in degrees, the same directions as
// the look mode's stick (X normal, Y inverted), so the same setting turns them around. Some states
// have scaled or clamped them (symmetrically) already.
//
// The mouse and gyro turn it here too (issue #61: the sniper scope didn't follow the mouse at all).
// This mode turns the aim at once, with no spring to ease it. Zoomed in, the stick turns slower;
// the mouse and gyro turn by the same part of the view: their turn is scaled by the zoom, the
// tangent of the field of view in use (the camera's + 0x74) against the unzoomed one's (+ 0x6C),
// as func_1510B128 sets it.
extern "C" void conker_aim_stick(uint8_t* rdram, recomp_context* ctx) {
#if defined(CONKER_RT64)
    if (turn_stick_x()) {
        ctx->f14.fl = -ctx->f14.fl;
    }
    if (turn_stick_y()) {
        ctx->f12.fl = -ctx->f12.fl;
    }
    ctx->f14.fl *= stick_speed();
    ctx->f12.fl *= stick_speed();

    const gpr camera = ctx->r16;
    // Aiming: Swap Sticks: this camera's player is aiming.
    note_aiming(rdram, camera, camera_player(rdram, camera));
    if (!is_player_one(rdram, camera)) {
        return;
    }
    const gpr view = (gpr)(int32_t)((uint32_t)MEM_W(0, (gpr)(int32_t)0x800BE628) + MEM_BU(0x23D, camera) * 0x180);
    constexpr float half_degrees_to_radians = 3.14159265358979f / 360.0f;
    const float fov = read_float(rdram, view, 0x74), unzoomed = read_float(rdram, view, 0x6C);
    float zoom = 1.0f;
    if (fov > 0.0f && unzoomed > 0.0f && fov < 180.0f && unzoomed < 180.0f) {
        zoom = std::clamp(std::tan(fov * half_degrees_to_radians) / std::tan(unzoomed * half_degrees_to_radians), 0.02f, 2.0f);
    }
    // Aiming Crosshair (crosshair.cpp): aiming, and zoomed in (the scope) or not.
    conker::crosshair::aiming(zoom < 0.9f);
    float mouse_yaw, mouse_pitch, gyro_yaw, gyro_pitch;
    if (!take_movement(mouse_yaw, mouse_pitch, gyro_yaw, gyro_pitch)) {
        return;
    }
    // The yaw's turn is subtracted, the pitch's added.
    ctx->f14.fl -= (mouse_yaw + gyro_yaw) * zoom;
    ctx->f12.fl += (mouse_pitch + gyro_pitch) * zoom;
#endif
}

// At the start of the two paths where the look mode works its yaw target out each frame from the way
// Conker faces ($s0 + 0x3D0 is his object, its + 0x7A his facing) less an aiming angle (+ 0x12 of
// $s0 + 0x3D4, an s16 the stick turns: 65536 to a turn, scaled by 0.35, D_800A33B4, on the second
// path). A yaw added to the target alone was thrown away the next frame: the view sprang back.
extern "C" void conker_look_yaw_from_facing(uint8_t* rdram, recomp_context* ctx) {
    aim_units_per_degree = 65536.0f / 360.0f;
}

extern "C" void conker_look_yaw_from_facing_scaled(uint8_t* rdram, recomp_context* ctx) {
    aim_units_per_degree = 65536.0f / 360.0f / 0.35f;
}

// Before the pitch clamp: $s0 is the look state, $t0 the targets (reloaded at 0x15120B40).
extern "C" void conker_look_targets(uint8_t* rdram, recomp_context* ctx) {
    conker::free_camera_look_mode(rdram, ctx->r16); // the Free Camera leaves this camera to the look mode
    frame = Frame{};
    const float units_per_degree = aim_units_per_degree;
    aim_units_per_degree = 0.0f;
#if defined(CONKER_RT64)
    // Aiming: Swap Sticks: this camera's player is aiming (the look mode, R-Look too: the stick aims, not moves).
    note_aiming(rdram, ctx->r16, camera_player(rdram, ctx->r16));
    if (is_player_one(rdram, ctx->r16)) {
        show_shotgun_laser(rdram, (gpr)(int32_t)MEM_W(0x3D0, ctx->r16));
    }
    // From CBFD-Recompiled V0.1.6 (MIT): Swap Sticks moves Conker like a shooter's character: he keeps facing where
    // the view looks, so the aim stays on the crosshair, and walks the way the left stick (or W, A, S, D) points from
    // the view's forward: forward, back, sideways or between. The view's yaw is his facing (+0x7A of +0x3D0) less the
    // aiming angle (+0x12 of +0x3D4, times 0.35 on the scaled path). Each frame the whole angle goes into his facing,
    // and his moving angle (+0x76), which the game walks him along, is set to the way pressed. Left to the game, he
    // turned his body toward the way he walked, the aim making up the difference only up to about 49 degrees.
    if ((units_per_degree != 0.0f) && conker::look_aim::swap_sticks_now(camera_player(rdram, ctx->r16))) {
        constexpr uint32_t c_up = 0x0008, c_down = 0x0004, c_left = 0x0002, c_right = 0x0001;
        const uint32_t held = (uint32_t)MEM_HU(0, (gpr)(int32_t)MEM_W(0x36C, ctx->r16));
        const int dx = ((held & c_right) ? 1 : 0) - ((held & c_left) ? 1 : 0);
        const int dy = ((held & c_up) ? 1 : 0) - ((held & c_down) ? 1 : 0);
        if (dx != 0 || dy != 0) {
            const int32_t offset = (int32_t)std::lround(std::atan2(-(double)dx, (double)dy) * 32768.0 / 3.14159265358979);
            const gpr aim = (gpr)(int32_t)MEM_W(0x3D4, ctx->r16);
            const gpr conker = (gpr)(int32_t)MEM_W(0x3D0, ctx->r16);
            const double facing_per_angle = (65536.0 / 360.0) / units_per_degree;
            const int32_t angle = (int32_t)MEM_H(0x12, aim);
            const uint16_t view = (uint16_t)((uint32_t)MEM_HU(0x7A, conker) - (uint32_t)std::lround(angle * facing_per_angle));
            const uint16_t moving = (uint16_t)((uint32_t)view + (uint32_t)offset);
            MEM_H(0x7A, conker) = (int16_t)view;
            MEM_H(0x12, aim) = 0;
            MEM_H(0x76, conker) = (int16_t)moving;
            aim_remainder = 0.0f;
        }
    }
    // Directions, all measured by playing: the yaw grows to the left and the pitch downward (the
    // game's stick is inverted: up looks down). The mouse's x grows to the right and its y
    // downward. recompinput's gyro gives the controller's turn on y (positive turning left) and
    // its tilt on x (positive tilting it back, toward you). Without inverting, the mouse and gyro
    // look the way they move: mouse or controller up looks up (take_movement).
    if (!is_player_one(rdram, ctx->r16)) {
        return;
    }
    // Aiming Crosshair (crosshair.cpp): the look mode, and its kind, which says what's aimed (if anything).
    conker::crosshair::look_mode((uint8_t)MEM_BU(0x23E, ctx->r16));
    float mouse_yaw, mouse_pitch, gyro_yaw, gyro_pitch;
    if (!take_movement(mouse_yaw, mouse_pitch, gyro_yaw, gyro_pitch)) {
        return;
    }

    const float yaw = mouse_yaw + gyro_yaw, pitch = mouse_pitch + gyro_pitch;
    if (yaw == 0.0f && pitch == 0.0f) {
        return;
    }
    const gpr targets = ctx->r8;
    write_float(rdram, targets, target_yaw, read_float(rdram, targets, target_yaw) + yaw);
    if (units_per_degree != 0.0f) {
        // Turn the aiming angle as far, for the next frame's target, which grows as it shrinks.
        const gpr aim = (gpr)(int32_t)MEM_W(0x3D4, ctx->r16);
        const float units = yaw * units_per_degree + aim_remainder;
        const int32_t whole = (int32_t)units;
        aim_remainder = units - (float)whole;
        // As the stick's turn does (func_15063A38): past +-9000 units the aim stops there and Conker turns by the
        // rest (his facing, +0x7A, and +0x76 with it), so his body follows (from CBFD-Recompiled V0.1.6): swung
        // fast, the mouse took the aim past it and his body stayed behind.
        constexpr int32_t aim_limit = 9000;
        int32_t angle = (int32_t)MEM_H(0x12, aim) - whole;
        if (angle < -aim_limit || angle > aim_limit) {
            const int32_t limit = (angle < 0) ? -aim_limit : aim_limit;
            const gpr conker = (gpr)(int32_t)MEM_W(0x3D0, ctx->r16);
            const uint16_t facing = (uint16_t)((uint32_t)MEM_HU(0x7A, conker) - (uint32_t)(angle - limit));
            MEM_H(0x7A, conker) = (int16_t)facing;
            MEM_H(0x76, conker) = (int16_t)facing;
            angle = limit;
        }
        MEM_H(0x12, aim) = (int16_t)angle;
    }
    frame.pitch_target_set = read_float(rdram, targets, target_pitch) + pitch;
    write_float(rdram, targets, target_pitch, frame.pitch_target_set);
    frame.targets_moved = true;
    if (option<Response>(options::mouse_response) == Response::Direct) {
        frame.direct_yaw += mouse_yaw;
        frame.direct_pitch += mouse_pitch;
    }
    if (option<Response>(options::gyro_response) == Response::Direct) {
        frame.direct_yaw += gyro_yaw;
        frame.direct_pitch += gyro_pitch;
    }
#endif
}

// After the springs: $s0 is the look state, $t0 the targets (reloaded at 0x15120E28 or 0x15120E88).
extern "C" void conker_look_currents(uint8_t* rdram, recomp_context* ctx) {
    conker::free_camera_look_mode(rdram, ctx->r16); // the Free Camera leaves this camera to the look mode
#if defined(CONKER_RT64)
    const gpr state = ctx->r16, targets = ctx->r8;
    // From CBFD-Recompiled V0.1.6 (MIT): with Swap Sticks, the view's yaw is the aim's: walking back and to the side
    // swung the look mode's current yaw off its target and the spring pulled it back, turning the camera with the
    // left stick. The current yaw is set to the target, and the target kept for the view (conker_look_view).
    {
        const int player = camera_player(rdram, state);
        if (conker::look_aim::swap_sticks_now(player)) {
            const float yaw = read_float(rdram, targets, target_yaw);
            write_float(rdram, state, current_yaw, yaw);
            write_float(rdram, targets, yaw_velocity, 0.0f);
            swap_view_yaw[player] = yaw;
            swap_view_yaw_set[player] = true;
        }
    }
    if (option<Response>(options::stick_response) == Response::Direct) {
        // The view is where the targets are, and the spring keeps no speed to overshoot with.
        write_float(rdram, state, current_yaw, read_float(rdram, targets, target_yaw));
        write_float(rdram, targets, current_pitch, read_float(rdram, targets, target_pitch));
        write_float(rdram, targets, yaw_velocity, 0.0f);
        write_float(rdram, targets, pitch_velocity, 0.0f);
        return;
    }
    if (!frame.targets_moved) {
        return;
    }
    write_float(rdram, state, current_yaw, read_float(rdram, state, current_yaw) + frame.direct_yaw);
    // The clamp may have held the pitch target back; the current pitch mustn't pass it either.
    const float target = read_float(rdram, targets, target_pitch);
    const float clamped = target - frame.pitch_target_set;
    float pitch = read_float(rdram, targets, current_pitch) + frame.direct_pitch;
    if ((clamped < 0.0f && pitch > target) || (clamped > 0.0f && pitch < target)) {
        pitch = target;
    }
    write_float(rdram, targets, current_pitch, pitch);
#endif
}
