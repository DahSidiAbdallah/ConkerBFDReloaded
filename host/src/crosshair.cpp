// Aiming Crosshair (Conker tab): a mark in the middle of the screen while Conker aims, so it's
// clear where a shot or a throw goes. Single player only.
//
// Overhauled with what CBFD-Recompiled V0.1.6's reticle (MIT) does better: it shows only for what's
// known to aim something, by the look mode's kind (crosshair::look_mode: the shotgun) and the second aiming
// mode (func_15126378; look_aim.cpp's conker_aim_stick) without zoom (the sniper scope draws its own).
// Only where it's exact, for shots that fly straight to the middle: thrown things (the barn's knives, the
// slingshot) fly in an arc that drops more the further they go, so no one spot on the screen is right at
// every distance (raised for a middle distance, it was a little off nearer and further: a player found it
// finicky and asked for it gone there). It's hidden during cutscenes and while a speech or thought bubble is up.
//
// Like the FPS counter (fps_counter.cpp) it's a recompui context of its own that takes no input,
// drawn over the game: a dot, a cross or a circle (Crosshair Style, Crosshair Color), made of plain
// elements. It's shown while the aiming mode ran in the last tenth of a second (the game runs at 30
// frames a second): it closes in as the aim comes up, fades out after, and kicks open as a shot goes off.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "recomp.h"
#include "ultramodern/ultramodern.hpp"
#include "recompui/recompui.h"
#include "recompinput/players.h"
#include "elements/ui_element.h"

#include "conker.hpp"

namespace {
    constexpr uint16_t button_r = 0x0010, button_l = 0x0020; // R_TRIG, L_TRIG
    std::atomic<uint16_t> buttons_held{0};
    std::atomic<int64_t> look_button_at{0}; // when R or L was last held (clock ticks)
}

namespace {
    using clock = std::chrono::steady_clock;
    constexpr auto still_aiming = std::chrono::milliseconds(100);

    std::atomic<int64_t> aimed_at{0}; // when the aiming mode last ran, unzoomed (clock ticks)
    std::atomic<int64_t> bubble_at{0}; // when a speech or thought bubble's text was last drawn
    std::atomic<bool> ui_ready = false; // recompui's UI exists (made on the render thread as RT64 starts)
    std::atomic<int64_t> fired_at{0}; // when Z (the shot) was last pressed
    bool created = false;
    recompui::ContextId context = recompui::ContextId::null();

    // Each part is there from the start, and the style picks which show.
    recompui::Element* mark = nullptr;     // all of it, centred: faded in and scaled
    recompui::Element* dot = nullptr;
    recompui::Element* bars[4] = {};       // up, down, left, right
    recompui::Element* circle = nullptr;
    int shown_style = -1, shown_color = -1;
    float shown = 0.0f, kick = 0.0f;       // 0 to 1: faded in; the kick of a shot, dying away
    float drawn_shown = -1.0f, drawn_kick = -1.0f;
    clock::time_point last_update;

    constexpr float mark_size = 64.0f;

    recompui::Element* part(float x, float y, float width, float height, float radius) {
        recompui::Element* e = context.create_element<recompui::Element>(mark);
        e->set_position(recompui::Position::Absolute);
        e->set_left(mark_size * 0.5f + x - width * 0.5f);
        e->set_top(mark_size * 0.5f + y - height * 0.5f);
        e->set_width(width);
        e->set_height(height);
        // A thin dark edge, so it shows on red and bright scenery too.
        e->set_border_width(2.0f);
        e->set_border_radius(radius);
        e->set_border_color({ 0x18, 0x08, 0x08, 0xC0 });
        return e;
    }

    void create() {
        context = recompui::create_context();
        context.open();
        context.set_captures_input(false);
        context.set_captures_mouse(false);
        // Centred on the window (the game's picture is centred in it at any aspect ratio).
        mark = context.create_element<recompui::Element>(context.get_root_element());
        mark->set_position(recompui::Position::Absolute);
        mark->set_left(50.0f, recompui::Unit::Percent);
        mark->set_top(50.0f, recompui::Unit::Percent);
        mark->set_margin_left(-mark_size * 0.5f);
        mark->set_margin_top(-mark_size * 0.5f);
        mark->set_width(mark_size);
        mark->set_height(mark_size);
        circle = part(0.0f, 0.0f, 44.0f, 44.0f, 22.0f);
        circle->set_border_width(3.0f);
        bars[0] = part(0.0f, -17.0f, 7.0f, 18.0f, 2.0f);
        bars[1] = part(0.0f, 17.0f, 7.0f, 18.0f, 2.0f);
        bars[2] = part(-17.0f, 0.0f, 18.0f, 7.0f, 2.0f);
        bars[3] = part(17.0f, 0.0f, 18.0f, 7.0f, 2.0f);
        dot = part(0.0f, 0.0f, 18.0f, 18.0f, 9.0f);
        context.close();
        created = true;
    }

    // The settings' style and colour (with the context open).
    void apply_look() {
        using Style = conker::crosshair::Style;
        const int style = (int)conker::crosshair::style(), color = (int)conker::crosshair::color();
        if (style == shown_style && color == shown_color) {
            return;
        }
        shown_style = style;
        shown_color = color;
        static constexpr recompui::Color colors[] = {
            { 0xFF, 0x20, 0x20, 0xF0 }, { 0x6C, 0xFF, 0x2C, 0xF0 }, { 0xFF, 0xD8, 0x28, 0xF0 }, { 0xFF, 0xFF, 0xFF, 0xF0 },
        };
        const recompui::Color c = colors[std::clamp(color, 0, 3)];
        const bool cross = style == (int)Style::Cross, ring = style == (int)Style::Circle;
        for (recompui::Element* bar : bars) {
            bar->set_background_color(c);
            bar->set_display(cross ? recompui::Display::Block : recompui::Display::None);
        }
        circle->set_border_color(c);
        circle->set_display(ring ? recompui::Display::Block : recompui::Display::None);
        dot->set_background_color(c);
        // A small one in the cross and the circle.
        const float size = (cross || ring) ? 9.0f : 18.0f;
        dot->set_width(size);
        dot->set_height(size);
        dot->set_left((mark_size - size) * 0.5f);
        dot->set_top((mark_size - size) * 0.5f);
        dot->set_border_radius(size * 0.5f);
    }
}


namespace {
    // Testing (CONKER_TEST_TRACK): which way the dot was asked for, at most twice a second.
    void track(const char* how) {
        static const bool on = std::getenv("CONKER_TEST_TRACK") != nullptr;
        static int64_t last = 0;
        const int64_t now = clock::now().time_since_epoch().count();
        if (on && now - last > (int64_t)std::chrono::duration_cast<clock::duration>(std::chrono::milliseconds(500)).count()) {
            last = now;
            std::printf("[crosshair] %s\n", how);
        }
    }
}

void conker::crosshair::aiming(bool zoomed) {
    track(zoomed ? "aiming, zoomed" : "aiming");
    if (!zoomed) {
        aimed_at = clock::now().time_since_epoch().count();
    }
}

void conker::crosshair::look_mode(uint8_t kind) {
    {
        char how[32];
        std::snprintf(how, sizeof how, "look mode runs, kind %02X", kind);
        track(how);
    }
    // Shown only for the look mode's kinds that aim a straight shot (the camera's +0x23E, which the look mode picks
    // its settings by), as CBFD-Recompiled V0.1.6's reticle does: the rest (plain R-Look 0x00, hypnotising the raptor,
    // reading "What To Do"...) aren't aiming anything, and the thrown things (the barn's knives 0x0A, the slingshot
    // 0x02) arc (see the top).
    if (kind != 0x3B) { // the shotgun (Spooky), aimed holding R
        return;
    }
    aimed_at = clock::now().time_since_epoch().count();
}

void conker::crosshair::set_buttons(uint16_t buttons) {
    constexpr uint16_t button_z = 0x2000;
    if ((buttons & button_z) && !(buttons_held.load() & button_z)) {
        fired_at = clock::now().time_since_epoch().count();
    }
    buttons_held = buttons;
    if ((buttons & (button_r | button_l)) != 0) {
        look_button_at = clock::now().time_since_epoch().count();
    }
}

void conker::crosshair::on_ui_ready() {
    ui_ready = true;
}

void conker::crosshair::update() {
    // Testing aid: CONKER_TEST_CROSSHAIR=1 shows it all the time (test_crosshair.flag, run_host.bat).
    static const bool test_always = std::getenv("CONKER_TEST_CROSSHAIR") != nullptr;
    if (test_always) {
        aimed_at = clock::now().time_since_epoch().count();
    }
    const auto last = clock::time_point(clock::duration(aimed_at.load()));
    // Single player only: in split screen the middle of the window isn't player 1's view.
    // Not while a cutscene plays, nor while a speech or thought bubble is up: the game uses the look
    // mode for some of those (Conker reading "What To Do", whose pages wait for a button and aren't
    // cutscenes), though nothing can be thrown then.
    const bool bubble = clock::now() - clock::time_point(clock::duration(bubble_at.load())) < std::chrono::milliseconds(250);
    const bool wanted = ui_ready && conker::crosshair::enabled() && ultramodern::is_game_started() &&
        recompinput::players::is_single_player_mode() && clock::now() - last < still_aiming &&
        !conker::qol::cutscene_playing() && !bubble && !conker::photo::active();
    const auto now = clock::now();
    const float dt = std::min(std::chrono::duration<float>(now - last_update).count(), 0.1f);
    last_update = now;
    if (!wanted && (!created || !recompui::is_context_shown(context))) {
        shown = 0.0f;
        kick = 0.0f;
        fired_at = 0;
        return;
    }
    if (!created) {
        create();
    }
    // In over 0.12 s, out over 0.08 s.
    shown = wanted ? std::min(shown + dt / 0.12f, 1.0f) : std::max(shown - dt / 0.08f, 0.0f);
    if (fired_at.exchange(0) != 0 && wanted) {
        kick = 1.0f;
    }
    kick = std::max(kick * std::exp(-dt * 9.0f) - dt * 0.2f, 0.0f);
    if (!wanted && shown <= 0.0f) {
        recompui::hide_context(context);
        return;
    }
    context.open();
    apply_look();
    if (shown != drawn_shown || kick != drawn_kick) {
        drawn_shown = shown;
        drawn_kick = kick;
        const float eased = 1.0f - (1.0f - shown) * (1.0f - shown);
        const float scale = 1.0f + 0.6f * (1.0f - eased) + 0.45f * kick;
        mark->set_opacity(eased);
        mark->set_scale_2D(scale, scale);
    }
    context.close();
    if (!recompui::is_context_shown(context)) {
        recompui::show_context(context, "");
    }
}

// func_150417AC starting: a speech or thought bubble's text is being drawn this frame.
extern "C" void conker_bubble_text_drawn(uint8_t*, recomp_context*) {
    bubble_at = clock::now().time_since_epoch().count();
}
