// The settings menu's tabs (recompui), with our own Conker tab first: the
// Classic/Modern experience switch and camera options.

#include <atomic>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "recompui/config.h"
#include "recompui/renderer.h"
#include "ultramodern/config.hpp"
#include "recompinput/recompinput.h"
#include "util/file.h"

#include "conker.hpp"

extern "C" volatile int rt64_conker_smooth_shading; // RT64 (rt64_rsp.cpp, patches/rt64_conker.patch)
extern volatile int conker_shadows_on, conker_sunlight_on; // sunlight.cpp: the settings
extern volatile int conker_reflections_on; // photo_mode.cpp: the setting; where they're drawn is up to the place
extern "C" volatile int rt64_conker_ambient_occlusion, rt64_conker_shadows, rt64_conker_glow, rt64_conker_reflections,
    rt64_conker_depth_of_field, rt64_conker_motion_blur, rt64_conker_grass, rt64_conker_round, rt64_conker_fur, rt64_conker_sharp_textures; // RT64 (rt64_conker_effects.cpp, patches/rt64_effects.patch)

namespace {
    namespace gfx = recompui::config::graphics::options;
    using namespace ultramodern::renderer;

    std::atomic<bool> skip_intro_enabled{ false };
    // Free Camera (General tab): Off, the right stick, or the right stick and the mouse.
    enum class FreeCamera : uint32_t { Off, Stick, StickAndMouse };
    std::atomic<uint32_t> free_camera_mode{ (uint32_t)FreeCamera::StickAndMouse };
    std::atomic<uint32_t> button_prompts_mode{ (uint32_t)conker::ButtonPrompts::Automatic };
    std::atomic<uint32_t> launcher_poster_choice{ 0 };
    // Set when the settings files still have the Free Camera as it was before it moved to the General
    // tab (an on/off switch on the Conker tab, and the mouse's own switch): carried over once loaded.
    std::optional<FreeCamera> free_camera_carried;
    std::atomic<bool> crosshair_on{ true };
    std::atomic<uint32_t> crosshair_style{ 0 }, crosshair_color{ 0 };
    // qol.cpp's options.
    std::atomic<bool> saving_icon_on{ true }, pause_unfocused_on{ true }, skip_cutscene_on{ false };
    std::atomic<bool> toggle_r_on{ false }, toggle_z_on{ false }, reduce_motion_on{ false }, always_hud_on{ false }, longer_spin_on{ false };
    std::atomic<int> cash_counter_mode{ 0 };
    std::atomic<bool> ledge_grab_on{ false };
    std::atomic<bool> photo_mode_on{ true };
    std::atomic<bool> invert_swimming_on{ false };
    std::atomic<int> longer_breath_mode{ 0 };
    std::atomic<bool> air_meter_on{ false };
    std::atomic<int> walk_button_mode{ 0 };

    enum class Experience : uint32_t { Classic, Modern, Custom };

    // Graphics options RT64 has that recompui's Graphics tab doesn't; added to that tab.
    namespace extra {
        const std::string texture_filter = "conker_texture_filter";
        const std::string upscale_2d = "conker_upscale_2d";
        const std::string screen_filter = "conker_screen_filter";
        const std::string shading = "conker_shading";
        const std::string show_fps = "show_fps"; // (fps_counter.cpp)
        const std::string conker_detail = "conker_detail"; // (model_detail.cpp)
        const std::string ambient_occlusion = "ambient_occlusion";
        const std::string shadows = "shadows";
        const std::string sunlight = "real_sunlight";
        const std::string glow = "light_glow";
        const std::string reflections = "reflections";
        const std::string richer_world = "richer_world";
        const std::string rounded_models = "rounded_models";
        const std::string fur = "fur";
        const std::string sharp_textures = "sharp_textures";
        const std::string depth_of_field = "depth_of_field";
        const std::string motion_blur = "motion_blur";
    }
    enum class ConkerDetail : uint32_t { AlwaysHighest, Original };
    std::atomic<bool> conker_detail_highest{ true };
    enum class TextureFilter : uint32_t { N64, Smooth };
    enum class Upscale2D : uint32_t { Original, ScaledOnly, All };
    enum class ScreenFilter : uint32_t { Sharp, Smooth };
    enum class Shading : uint32_t { Original, Smooth };

    uint32_t graphics_value(const std::string& id) {
        auto value = recompui::config::get_graphics_config().get_option_value(id);
        const uint32_t* v = std::get_if<uint32_t>(&value);
        return v != nullptr ? *v : 0;
    }

    // Called by recompui whenever it applies the graphics settings to RT64.
    void extend_rt64_config(RT64::UserConfiguration& rt64) {
        rt64.threePointFiltering = (TextureFilter)graphics_value(extra::texture_filter) == TextureFilter::N64;
        switch ((Upscale2D)graphics_value(extra::upscale_2d)) {
            case Upscale2D::Original: rt64.upscale2D = RT64::UserConfiguration::Upscale2D::Original; break;
            case Upscale2D::ScaledOnly: rt64.upscale2D = RT64::UserConfiguration::Upscale2D::ScaledOnly; break;
            case Upscale2D::All: rt64.upscale2D = RT64::UserConfiguration::Upscale2D::All; break;
        }
        rt64.filtering = (ScreenFilter)graphics_value(extra::screen_filter) == ScreenFilter::Sharp
            ? RT64::UserConfiguration::Filtering::AntiAliasedPixelScaling
            : RT64::UserConfiguration::Filtering::Linear;
    }

    void add_extra_graphics_options() {
        recomp::config::Config& graphics = recompui::config::get_graphics_config();
        graphics.add_enum_option(extra::texture_filter, "Texture Filtering",
            "How textures are smoothed."
            "<br /><recomp-color primary>N64</recomp-color>: the console's own three-point filtering, exactly as textures looked on the N64."
            "<br /><recomp-color primary>Smooth</recomp-color>: standard filtering, which blends them a little more evenly.",
            { { TextureFilter::N64, "N64", "N64" }, { TextureFilter::Smooth, "Smooth", "Smooth" } },
            TextureFilter::N64);
        // RT64 has a third choice, ScaledOnly (sharpen only the 2D the game scales); tested
        // side by side on the menus and the pause screen it looked the same as Original, so
        // it isn't offered.
        graphics.add_enum_option(extra::upscale_2d, "2D Graphics",
            "How text, menus and the HUD are drawn."
            "<br /><recomp-color primary>Original</recomp-color>: at the N64's resolution, pixels and all."
            "<br /><recomp-color primary>Smooth</recomp-color>: at full resolution, sharp at any size.",
            { { Upscale2D::Original, "Original", "Original" }, { Upscale2D::All, "All", "Smooth" } },
            Upscale2D::Original);
        graphics.add_enum_option(extra::screen_filter, "Screen Filter",
            "How the picture is stretched to fill the window when the resolution is lower than the window's."
            "<br /><recomp-color primary>Sharp</recomp-color>: crisp pixels."
            "<br /><recomp-color primary>Smooth</recomp-color>: softly blended.",
            { { ScreenFilter::Sharp, "Sharp", "Sharp" }, { ScreenFilter::Smooth, "Smooth", "Smooth" } },
            ScreenFilter::Sharp);
        graphics.add_enum_option(extra::shading, "Shading (experimental)",
            "How torches, lamps and fires light the world."
            "<br /><recomp-color primary>Original</recomp-color>: worked out at the corners of each triangle, as on the N64, so pools of light look "
            "blotchy and angular."
            "<br /><recomp-color primary>Smooth</recomp-color>: worked out for every pixel, for soft, round pools of light.",
            { { Shading::Original, "Original", "Original" }, { Shading::Smooth, "Smooth", "Smooth" } },
            Shading::Original);
        // Drawn over the finished 3D picture (rt64_conker_effects.cpp): never the HUD or the menus, and not in split screen.
        struct Effect { const std::string& id; const char* name; const char* description; volatile int* on; };
        static const Effect effects[] = {
            { extra::richer_world, "Richer World (experimental)",
                "Walls and floors get depth, grass grows, clouds drift and dust floats in the air."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &rt64_conker_grass },
            { extra::rounded_models, "Rounded Models (experimental)",
                "Conker, the other characters and objects are round where the N64 could only draw flat pieces, and the small bees are 3D."
                "<br /><br />The N64 game doesn't have this.", &rt64_conker_round },
            { extra::fur, "Fur (experimental)",
                "Conker and the furry characters he meets have coats of real hairs, in their own colours."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &rt64_conker_fur },
            { extra::sharp_textures, "Sharper Textures (experimental)",
                "The game's own textures are redrawn with clean outlines as they load. A texture pack you've added goes first."
                "<br /><br />The N64 game doesn't have this.", &rt64_conker_sharp_textures },
            { extra::shadows, "Shadows (experimental)",
                "Lamps, fires and the sun light what they can reach, and everything in their way casts a shadow."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &conker_shadows_on },
            { extra::sunlight, "Real Sunlight (experimental)",
                "Places outdoors are lit by one sun: gold where it shines, cool in the shade, with long soft shadows and light in the air. The big outdoor places get skies with 3D clouds, and Windy also gets clear water, birds and butterflies."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &conker_sunlight_on },
            { extra::ambient_occlusion, "Ambient Occlusion (experimental)",
                "Softly darkens corners and creases, and lets light bounce off bright things onto what's near them."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &rt64_conker_ambient_occlusion },
            { extra::reflections, "Reflections (experimental)",
                "Water and shiny metal reflect the world around them."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &conker_reflections_on },
            { extra::glow, "Light Glow (experimental)",
                "Fire, lamps and other bright things glow, and light up what's near them. With Shadows on, the air around lamps glows too."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &rt64_conker_glow },
            { extra::depth_of_field, "Depth of Field (experimental)",
                "What's far behind Conker, or right in front of the camera, goes softly out of focus, as in a film."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &rt64_conker_depth_of_field },
            { extra::motion_blur, "Motion Blur (experimental)",
                "The world blurs a little as the camera moves quickly. Conker stays sharp."
                "<br /><br />The N64 game doesn't have this. Not used in split screen.", &rt64_conker_motion_blur },
        };
        for (const Effect& effect : effects) {
            graphics.add_enum_option(effect.id, effect.name, effect.description, { { 0u, "Off", "Off" }, { 1u, "On", "On" } }, 0u);
            graphics.add_option_change_callback(effect.id,
                [on = effect.on](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                    *on = std::get<uint32_t>(cur) != 0 ? 1 : 0;
                });
        }
        graphics.add_enum_option(extra::show_fps, "Show FPS",
            "Shows the frame rate in the top-right corner while you play, to spot slowdowns."
            "<br /><recomp-color primary>FPS</recomp-color> is the frames drawn to the screen each second (with the smooth frame rate, "
            "more than the game makes): a drop there is the PC falling behind."
            "<br /><recomp-color primary>Game</recomp-color> is the frames the game itself makes, up to 30: a drop there with FPS "
            "steady is the game's own slowdown, as on the N64.",
            { { 0u, "Off", "Off" }, { 1u, "On", "On" } }, 0u);
        graphics.add_enum_option(extra::conker_detail, "Conker's Detail",
            "Characters have a few models, from the most detailed down, and the game picks one by how far the "
            "camera is, and whether they're moving."
            "<br /><recomp-color primary>Always Highest</recomp-color>: Conker stays on his most detailed model, so it no "
            "longer swaps as the camera pulls back or as he starts and stops walking. Multiplayer is left as it was."
            "<br /><recomp-color primary>Original</recomp-color>: the game picks, as on the N64.",
            { { ConkerDetail::AlwaysHighest, "AlwaysHighest", "Always Highest" }, { ConkerDetail::Original, "Original", "Original" } },
            ConkerDetail::AlwaysHighest);
        graphics.add_option_change_callback(extra::conker_detail,
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                conker_detail_highest = (ConkerDetail)std::get<uint32_t>(cur) == ConkerDetail::AlwaysHighest;
            });
        graphics.add_option_change_callback(extra::shading,
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                rt64_conker_smooth_shading = (Shading)std::get<uint32_t>(cur) == Shading::Smooth ? 1 : 0;
            });
        // It only does anything below the window's resolution, so it's hidden at Auto.
        graphics.add_option_hidden_dependency(extra::screen_filter, gfx::res_option, Resolution::Auto);
        for (const std::string* id : { &extra::texture_filter, &extra::upscale_2d, &extra::screen_filter }) {
            graphics.add_option_change_callback(*id,
                [](recomp::config::ConfigValueVariant, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext context) {
                    if (context != recomp::config::OptionChangeContext::Temporary) {
                        recompui::renderer::refresh_user_config_extension();
                    }
                });
        }
        recompui::renderer::set_user_config_extension(extend_rt64_config);
    }

    // What Classic and Modern set. Classic: the game as it looked, ran and played on the N64 (4:3,
    // 30 fps, native resolution, no smoothing of edges, N64 texture filtering, the full intro, the
    // game's own camera and field of view, no mouse, no air meter). Modern: widescreen, the display's
    // frame rate, the window's resolution, 4x anti-aliasing, smooth textures, 2D and shading, straight to
    // the save menu, the free camera, the mouse turning the camera and aiming directly, twin-stick aiming (Swap Sticks,
    // Move While Shooting), Ledge Grab, the Longer Tail Spin and the air meter. Settings that
    // are about the player's hands or controller (invert, turning speed, rumble, gyro) are left alone.
    enum class Tab { Graphics, Conker, Accessibility, General };
    struct PresetSetting {
        Tab tab;
        std::string id;
        std::optional<recomp::config::ConfigValueVariant> classic, modern; // none: not set by it
    };

    const std::vector<PresetSetting>& preset_settings() {
        static const std::vector<PresetSetting> settings = [] {
            using V = recomp::config::ConfigValueVariant;
            auto e = [](auto value) { return V{ (uint32_t)value }; };
            std::vector<PresetSetting> list{
                { Tab::Graphics, gfx::res_option, e(Resolution::Original), e(Resolution::Auto) },
                { Tab::Graphics, gfx::ar_option, e(AspectRatio::Original), e(AspectRatio::Expand) },
                { Tab::Graphics, gfx::rr_option, e(RefreshRate::Original), e(RefreshRate::Display) },
                { Tab::Graphics, gfx::msaa_option, e(Antialiasing::None), e(Antialiasing::MSAA4X) },
                { Tab::Graphics, gfx::hr_option, e(HUDRatioMode::Original), e(HUDRatioMode::Clamp16x9) },
                { Tab::Graphics, extra::texture_filter, e(TextureFilter::N64), e(TextureFilter::Smooth) },
                { Tab::Graphics, extra::upscale_2d, e(Upscale2D::Original), e(Upscale2D::All) },
                { Tab::Graphics, extra::shading, e(Shading::Original), e(Shading::Smooth) },
                { Tab::Graphics, extra::shadows, 0u, 1u },
                { Tab::Graphics, extra::ambient_occlusion, 0u, 1u },
                { Tab::Graphics, extra::reflections, 0u, 1u },
                { Tab::Graphics, extra::richer_world, 0u, std::nullopt },
                { Tab::Graphics, extra::rounded_models, 0u, std::nullopt },
                { Tab::Graphics, extra::fur, 0u, std::nullopt },
                { Tab::Graphics, extra::sunlight, 0u, std::nullopt },
                { Tab::Graphics, extra::sharp_textures, 0u, std::nullopt },
                { Tab::Graphics, extra::glow, 0u, 1u },
                { Tab::Graphics, extra::depth_of_field, 0u, 1u },
                { Tab::Graphics, extra::motion_blur, 0u, 1u },
                { Tab::Graphics, extra::conker_detail, e(ConkerDetail::Original), e(ConkerDetail::AlwaysHighest) },
                // Only matters below the window's resolution, as in Classic.
                { Tab::Graphics, extra::screen_filter, e(ScreenFilter::Sharp), std::nullopt },
                { Tab::Conker, "skip_intro", V{ false }, V{ true } },
                { Tab::General, "free_camera", e(FreeCamera::Off), e(FreeCamera::StickAndMouse) },
                { Tab::Conker, "aiming_crosshair", V{ false }, V{ true } },
                { Tab::Conker, "saving_icon", V{ false }, V{ true } },
                { Tab::Accessibility, "pause_unfocused", V{ false }, V{ true } },
                { Tab::Conker, "skip_any_cutscene", V{ false }, V{ true } },
                { Tab::General, recompui::config::general::options::mouse_sensitivity, V{ 0.0 }, V{ 50.0 } },
                { Tab::General, "look_mouse_response", e(0u /* Smooth */), e(1u /* Direct */) },
                // The original's air face only, or a bar under it too.
                { Tab::Accessibility, "air_meter", V{ false }, V{ true } },
                // Conker's moves as on the N64, or catching edges and a longer hover with his tail.
                { Tab::Accessibility, "ledge_grab", V{ false }, V{ true } },
                { Tab::Accessibility, "longer_tail_spin", V{ false }, V{ true } },
                // The original's view; Modern leaves it to the player.
                { Tab::General, "camera_field_of_view_degrees", V{ 50.0 }, std::nullopt },
                // The N64 buttons, or (as modern games do) the keys and mouse buttons while you play with them.
                { Tab::General, "button_prompts", e(conker::ButtonPrompts::Controller), e(conker::ButtonPrompts::Automatic) },
                // Aiming as on the N64 (the stick aims, a shot stops Conker), or twin-stick: the right stick aims, the
                // left moves, and he walks as he fires.
                { Tab::General, "aim_swap_sticks", e(0u /* Off */), e(1u /* On */) },
                { Tab::General, "aim_move_while_shooting", e(0u /* Off */), e(1u /* On */) },
                { Tab::General, "aim_face_camera", e(0u /* Off */), e(1u /* On */) },
                // Small pushes of the stick aim slowly.
                { Tab::General, "aim_stick_fine", e(0u /* Off */), e(1u /* On */) },
            };
            return list;
        }();
        return settings;
    }

    recomp::config::Config& tab_config(Tab tab) {
        // Looked up each time: the tabs' configs move in memory as tabs are added.
        switch (tab) {
            case Tab::Graphics: return recompui::config::get_graphics_config();
            case Tab::General: return recompui::config::get_general_config();
            case Tab::Accessibility: return recompui::config::get_config("accessibility");
            case Tab::Conker: default: return recompui::config::get_config("conker");
        }
    }

    const std::optional<recomp::config::ConfigValueVariant>& preset_value(const PresetSetting& setting, Experience experience) {
        return experience == Experience::Modern ? setting.modern : setting.classic;
    }

    // Set while the Conker tab's Experience is being changed by us, not the player, and while
    // Classic or Modern is being applied.
    bool syncing_experience = false;

    // Every setting can always be changed: changing one that Classic or Modern decides makes it Custom (watch_preset_settings).
    // Only the opening is kept from being skipped for Christmas. MSAA stays greyed out on graphics cards that can't do it
    // (recompui greys it out itself then).
    void lock_preset_settings() {
        tab_config(Tab::Conker).update_option_disabled("skip_intro", conker::christmas::keeps_opening());
    }

    void apply_experience(Experience experience) {
        lock_preset_settings();
        if (experience == Experience::Custom) {
            return;
        }
        syncing_experience = true;
        for (Tab tab : { Tab::Graphics, Tab::Conker, Tab::Accessibility, Tab::General }) {
            recomp::config::Config& config = tab_config(tab);
            bool changed = false;
            for (const PresetSetting& setting : preset_settings()) {
                const auto& value = preset_value(setting, experience);
                if (setting.tab == tab && value.has_value()) {
                    // update_option_value also has the open settings page show the new value
                    // (set_option_value alone changed it unseen: the switches stayed as they were).
                    config.update_option_value(setting.id, *value);
                    changed = true;
                }
            }
            if (changed && tab != Tab::Conker) {
                config.save_config(); // the Graphics tab's also applies it to the renderer
            }
        }
        syncing_experience = false;
        recompui::renderer::refresh_user_config_extension();
    }

    // The player changed a setting that Classic or Modern decides: it's Custom from then on, with everything else as it was
    // (issue #61: they were greyed out until Custom was picked, and a controller skipped over them).
    void watch_preset_settings() {
        for (const PresetSetting& setting : preset_settings()) {
            if (setting.id == gfx::msaa_option && !recompui::renderer::RT64SamplePositionsSupported()) {
                continue;
            }
            tab_config(setting.tab).add_option_change_callback(setting.id,
                [&setting](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext context) {
                    // (The Graphics tab's count once they're applied.)
                    if (syncing_experience || context != recomp::config::OptionChangeContext::Permanent) {
                        return;
                    }
                    recomp::config::Config& conker = recompui::config::get_config("conker");
                    const Experience experience = (Experience)std::get<uint32_t>(conker.get_option_value("experience"));
                    if (experience == Experience::Custom) {
                        return;
                    }
                    const auto& value = preset_value(setting, experience);
                    if (!value.has_value() || *value == cur) {
                        return;
                    }
                    syncing_experience = true;
                    conker.update_option_value("experience", (uint32_t)Experience::Custom);
                    syncing_experience = false;
                    conker.save_config();
                });
        }
    }

    // After every tab has loaded: the saved Experience's settings are set (Classic and Modern decide
    // theirs, including settings added since they were saved).
    void enforce_experience() {
        const Experience saved = (Experience)std::get<uint32_t>(recompui::config::get_config("conker").get_option_value("experience"));
        apply_experience(saved);
        if (saved != Experience::Custom) {
            recompui::config::get_config("conker").save_config();
            recompui::config::get_config("accessibility").save_config();
            recompui::config::get_general_config().save_config();
        }
        watch_preset_settings();
    }

    // Testing: CONKER_TEST_CHANGE=1 changes settings as the menu does, and prints what Experience is then.
    void test_changes() {
        recomp::config::Config& conker = recompui::config::get_config("conker");
        recomp::config::Config& graphics = recompui::config::get_graphics_config();
        auto say = [&](const char* what) {
            int greyed = 0;
            for (const PresetSetting& setting : preset_settings()) {
                greyed += tab_config(setting.tab).is_config_option_disabled(tab_config(setting.tab).get_config_schema().options_by_id.at(setting.id)) ? 1 : 0;
            }
            std::printf("[settings] %s: experience %u, reflections %u, fur %u, ledge grab %d, greyed out %d\n", what,
                std::get<uint32_t>(conker.get_option_value("experience")), std::get<uint32_t>(graphics.get_option_value(extra::reflections)),
                std::get<uint32_t>(graphics.get_option_value(extra::fur)),
                (int)std::get<bool>(recompui::config::get_config("accessibility").get_option_value("ledge_grab")), greyed);
        };
        say("as it starts");
        for (Experience experience : { Experience::Modern, Experience::Classic }) {
            const uint32_t on = experience == Experience::Modern ? 0u : 1u;
            conker.update_option_value("experience", (uint32_t)experience);
            say("picked");
            graphics.update_option_value(extra::reflections, on);
            say("reflections changed, not applied");
            graphics.save_config();
            say("applied");
            conker.update_option_value("experience", (uint32_t)experience);
            say("picked again");
            recompui::config::get_config("accessibility").update_option_value("ledge_grab", on != 0);
            say("ledge grab changed");
        }
        conker.update_option_value("experience", (uint32_t)Experience::Modern);
        graphics.update_option_value(extra::fur, 1u);
        graphics.save_config();
        say("Modern, fur on (Modern leaves it to the player)");
    }

    // Launcher Poster's description, with a picture of the poster picked (Random: all of them, small). The
    // pictures (assets/menu/poster_preview_<n>.png) are loaded by frontend.cpp.
    constexpr uint32_t launcher_posters = 10;
    std::string launcher_poster_about(uint32_t choice) {
        std::string about = "The picture behind the launcher's menu. It changes as soon as you pick one, and the picture "
            "below shows it.<br /><recomp-color primary>Current</recomp-color>: the collage of the game's moments. "
            "<recomp-color primary>Old</recomp-color>: Conker at the bar, from before 1.4.0. "
            "<recomp-color primary>King</recomp-color>, <recomp-color primary>Chainsaw</recomp-color>, "
            "<recomp-color primary>Dollar Eyes</recomp-color>, <recomp-color primary>Panther King</recomp-color> and "
            "<recomp-color primary>Three Scenes</recomp-color>: scenes from the game's opening. "
            "<recomp-color primary>Gregg</recomp-color> and <recomp-color primary>Berri</recomp-color>: two of the characters you meet. "
            "<recomp-color primary>Christmas</recomp-color>: Conker's idea of a merry one. It also takes Current's place by itself from "
            "December 18 to January 3. "
            "<recomp-color primary>Random</recomp-color>: a different one each time you start.<br /><br />";
        if (choice < launcher_posters) {
            about += "<img src=\"?/conker/poster_preview_" + std::to_string(choice) + "\" style=\"width: 480dp; height: 270dp;\" />";
        } else {
            for (uint32_t i = 0; i < launcher_posters; i++) {
                about += "<img src=\"?/conker/poster_preview_" + std::to_string(i) +
                    "\" style=\"width: 160dp; height: 90dp; margin: 0 6dp 6dp 0;\" />";
            }
        }
        return about;
    }

    void create_conker_tab() {
        recomp::config::Config& conker = recompui::config::create_config_tab("Conker", "conker", false);
        conker.add_enum_option(
            "experience", "Experience",
            "A quick way to set up the whole game."
            "<br /><br /><recomp-color primary>Classic</recomp-color>: as it was on the N64 (4:3, 30 frames per second, the original resolution, the "
            "full intro, and the game's own camera and field of view)."
            "<br /><br /><recomp-color primary>Modern</recomp-color>: the recommended settings (widescreen, your display's frame rate, full resolution, "
            "anti-aliasing, smooth textures and lighting, straight to the save menu, the free camera, the aiming "
            "crosshair, mouse control, the air meter, and button prompts that follow your keyboard, mouse or controller)."
            "<br /><br /><recomp-color primary>Custom</recomp-color>: set everything yourself.<br /><br />Changing a setting that Classic or "
            "Modern decides switches to Custom by itself. Invert, turning speed, rumble and gyro always stay as you set them.",
            { { Experience::Classic, "Classic", "Classic" }, { Experience::Modern, "Modern", "Modern" },
              { Experience::Custom, "Custom", "Custom" } },
            Experience::Modern);
        conker.add_option_change_callback("experience",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext context) {
                if (context == recomp::config::OptionChangeContext::Load) {
                    // The other tabs load after this one: enforce_experience applies it once they have.
                } else if (!syncing_experience) {
                    // The player picked one.
                    apply_experience((Experience)std::get<uint32_t>(cur));
                    recompui::config::get_config("conker").save_config();
                    recompui::config::get_config("accessibility").save_config();
                    recompui::config::get_general_config().save_config();
                }
            });
        conker.add_bool_option(
            "skip_intro", "Skip Intro",
            "Starts the game <recomp-color primary>straight at the save menu</recomp-color> in the bar, skipping the legal screens, the Nintendo "
            "logo and the opening scene.<br />From December 18 to January 3 the opening always plays, for Christmas, and this is greyed out. "
            "Your choice comes back after that.",
            false);
        conker.add_option_change_callback("skip_intro",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                skip_intro_enabled = std::get<bool>(cur);
            });
        conker.add_bool_option(
            "aiming_crosshair", "Aiming Crosshair",
            "Shows a <recomp-color primary>crosshair</recomp-color> in the middle of the screen while Conker aims a gun that shoots "
            "straight (the shotgun, the magnum), where the shot goes. Not for thrown things (the knives, the slingshot): they "
            "fly in an arc, so no one spot is right at every distance. It stays hidden when you just look around with R, and "
            "during cutscenes. The sniper scope keeps its own crosshair; the original game has none elsewhere.",
            true);
        conker.add_option_change_callback("aiming_crosshair",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                crosshair_on = std::get<bool>(cur);
            });
        conker.add_enum_option("crosshair_style", "Crosshair Style", "What the Aiming Crosshair looks like.",
            { { 0u, "Dot", "Dot" }, { 1u, "Cross", "Cross" }, { 2u, "Circle", "Circle" } }, 0u);
        conker.add_option_change_callback("crosshair_style",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                crosshair_style = std::get<uint32_t>(cur);
            });
        conker.add_enum_option("crosshair_color", "Crosshair Color", "The Aiming Crosshair's colour.",
            { { 0u, "Red", "Red" }, { 1u, "Green", "Green" }, { 2u, "Yellow", "Yellow" }, { 3u, "White", "White" } }, 0u);
        conker.add_option_change_callback("crosshair_color",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                crosshair_color = std::get<uint32_t>(cur);
            });
        auto add_bool = [&conker](const char* id, const char* name, const char* about, bool fallback, std::atomic<bool>* target) {
            conker.add_bool_option(id, name, about, fallback);
            conker.add_option_change_callback(id,
                [target](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                    *target = std::get<bool>(cur);
                });
        };
        add_bool("skip_any_cutscene", "Skip Any Cutscene (experimental)",
            "<recomp-color primary>Hold L</recomp-color> to skip any cutscene, even the first time you see it and the ones the original never "
            "lets you skip, like the opening. \"Hold to Skip\" shows in the corner with a ring that fills while you "
            "hold, so a quick press never skips by accident.", false, &skip_cutscene_on);
        add_bool("photo_mode", "Photo Mode (experimental)",
            "Press <recomp-color primary>P</recomp-color> (or hold <recomp-color primary>L</recomp-color> and press "
            "<recomp-color primary>D-pad Down</recomp-color>) while playing to freeze the game and take pictures. The HUD hides and "
            "the camera is yours:"
            "<br /><recomp-color primary>Right stick / mouse</recomp-color>: turn around the scene."
            "<br /><recomp-color primary>Left stick</recomp-color>: move (hold <recomp-color primary>L</recomp-color>: up and down)."
            "<br /><recomp-color primary>Z / R / scroll wheel</recomp-color>: closer and further."
            "<br /><recomp-color primary>D-pad</recomp-color>: the panel. Show or hide Conker, pick his pose (his idle animations) and his face, "
            "give him a hat or something to hold (from the game's own), play or pause the pose and step a frame at a time, and "
            "set the lens, tilt, filter and vignette."
            "<br /><recomp-color primary>A</recomp-color>: save a picture (in the Photos folder, next to your settings)."
            "<br />The hints at the bottom of the screen show your own buttons or keys."
            "<br /><recomp-color primary>Start</recomp-color>: hide the panel. <recomp-color primary>B</recomp-color> or "
            "<recomp-color primary>P</recomp-color>: back to the game.",
            true, &photo_mode_on);
        add_bool("saving_icon", "Autosave Icon",
            "Shows Conker's head in the <recomp-color primary>bottom-right corner</recomp-color> while the game saves (at checkpoints and on the "
            "save menu), so you know your progress is safe. The original game shows none.", true, &saving_icon_on);
        conker.add_enum_option("christmas", "Christmas",
            "Conker and everyone in the bar put on Santa hats, the bar is decorated, and there's snow on the menus and on the opening's "
            "Rareware sign. The launcher has its Christmas poster. The story never changes.<br />"
            "<recomp-color primary>Automatic</recomp-color>: from December 18 to January 3. "
            "<recomp-color primary>Always</recomp-color> and <recomp-color primary>Never</recomp-color>: whatever the date.<br />"
            "From December 18 to January 3 the opening always plays, unless this is on Never.",
            { { 0u, "Automatic", "Automatic" }, { 1u, "Always", "Always" }, { 2u, "Never", "Never" } }, 0u);
        conker.add_option_change_callback("christmas",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext context) {
                conker::christmas::set_choice(std::get<uint32_t>(cur));
                if (context != recomp::config::OptionChangeContext::Load) {
                    lock_preset_settings();
                }
            });
        // The posters: frontend.cpp's poster_folders, in this order, then Random.
        conker.add_enum_option("launcher_poster", "Launcher Poster", launcher_poster_about(0),
            { { 0u, "Current", "Current" }, { 1u, "Old", "Old" }, { 2u, "King", "King" }, { 3u, "Chainsaw", "Chainsaw" },
              { 4u, "DollarEyes", "Dollar Eyes" }, { 5u, "PantherKing", "Panther King" }, { 6u, "ThreeScenes", "Three Scenes" },
              { 7u, "Gregg", "Gregg" }, { 8u, "Berri", "Berri" }, { 9u, "Christmas", "Christmas" },
              { 10u, "Random", "Random" } },
            0u);
        conker.add_option_change_callback("launcher_poster",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                launcher_poster_choice = std::get<uint32_t>(cur);
                recompui::config::get_config("conker").update_option_description("launcher_poster", launcher_poster_about(launcher_poster_choice));
            });
    }

    // The Accessibility tab: options that make the game easier to see, play and control.
    void create_accessibility_tab() {
        recomp::config::Config& accessibility = recompui::config::create_config_tab("Accessibility", "accessibility", false);
        auto add_bool = [&accessibility](const char* id, const char* name, const char* about, bool fallback, std::atomic<bool>* target) {
            accessibility.add_bool_option(id, name, about, fallback);
            accessibility.add_option_change_callback(id,
                [target](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                    *target = std::get<bool>(cur);
                });
        };
        // Controls.
        add_bool("toggle_r_look", "Toggle R-Look",
            "<recomp-color primary>Press R</recomp-color> once to start looking around and again to stop, instead of holding it down.",
            false, &toggle_r_on);
        add_bool("toggle_crouch", "Toggle Crouch",
            "<recomp-color primary>Press Z</recomp-color> once to crouch and again to stand up, instead of holding it down.", false, &toggle_z_on);
        accessibility.add_enum_option("walk_button", "Walk Button (experimental)",
            "Makes Conker <recomp-color primary>walk</recomp-color> instead of run, with his own walking animation, for tight spots and narrow "
            "ledges. You still steer with the stick, and pushing it less goes slower still. L isn't used during play."
            "<br /><recomp-color primary>Off</recomp-color>: as in the original (a gentle push on the stick also walks)."
            "<br /><recomp-color primary>Hold L</recomp-color>: walk while you hold L."
            "<br /><recomp-color primary>Toggle L</recomp-color>: tap L to switch between walking and running.",
            { { 0u, "Off", "Off" }, { 1u, "HoldL", "Hold L" }, { 2u, "ToggleL", "Toggle L" } }, 0u);
        accessibility.add_option_change_callback("walk_button",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                walk_button_mode = (int)std::get<uint32_t>(cur);
            });
        add_bool("invert_swimming", "Invert Swimming",
            "Underwater, <recomp-color primary>pushing up swims up</recomp-color> and pushing down swims down (on a controller or the keyboard). "
            "In the original, swimming underwater steers like a plane: pushing up dives. Swimming on the surface isn't affected.",
            false, &invert_swimming_on);
        accessibility.add_enum_option("longer_breath", "Longer Breath (experimental)",
            "How long Conker can stay <recomp-color primary>underwater</recomp-color> before he starts running out of air. His face in the "
            "bubble, the gasps and the warnings all follow it."
            "<br /><recomp-color primary>Original</recomp-color>: as in the original (about 40 seconds)."
            "<br /><recomp-color primary>Longer</recomp-color>: twice as long (about a minute and a half)."
            "<br /><recomp-color primary>Much Longer</recomp-color>: four times as long (about three minutes).",
            { { 0u, "Original", "Original" }, { 1u, "Longer", "Longer" }, { 2u, "MuchLonger", "Much Longer" } }, 0u);
        accessibility.add_option_change_callback("longer_breath",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                longer_breath_mode = (int)std::get<uint32_t>(cur);
            });
        add_bool("air_meter", "Air Meter",
            "Shows a <recomp-color primary>bar</recomp-color> under Conker's face while he's underwater, emptying as his air runs out, "
            "green when full, then yellow, orange and red. It follows Longer Breath.",
            false, &air_meter_on);
        // Help getting around.
        add_bool("ledge_grab", "Ledge Grab (experimental)",
            "When Conker <recomp-color primary>walks off</recomp-color> anything high (a platform, a table, a box), he catches the edge and hangs on "
            "instead of falling, as he does on some beams in the original. Coming down from a <recomp-color primary>jump</recomp-color> just short of a "
            "ledge, he catches it too. Small steps and jumping away from an edge work as normal."
            "<br /><br />While hanging:"
            "<br /><recomp-color primary>A</recomp-color>: climb up."
            "<br /><recomp-color primary>Push toward the edge</recomp-color>: hop up."
            "<br />Press <recomp-color primary>B</recomp-color> or <recomp-color primary>push away</recomp-color>: let go.",
            false, &ledge_grab_on);
        add_bool("longer_tail_spin", "Longer Tail Spin (experimental)",
            "Conker's <recomp-color primary>tail spin</recomp-color> (press A again in the air) floats higher and glides down more slowly, so he "
            "stays up about a third longer. Off matches the original; on lets you reach a little further than the "
            "levels were made for.",
            false, &longer_spin_on);
        // On screen.
        add_bool("always_show_hud", "Always Show Health",
            "Keeps Conker's <recomp-color primary>health</recomp-color> (the chocolate) on screen all the time, instead of only for a few seconds "
            "after it changes.", false, &always_hud_on);
        accessibility.add_enum_option("cash_counter", "Show Cash",
            "Shows your <recomp-color primary>cash</recomp-color> in the top-right corner while you play, just as on the pause screen, counting up "
            "or down when it changes. The original only shows it on the pause screen."
            "<br /><recomp-color primary>Off</recomp-color>: as in the original."
            "<br /><recomp-color primary>When It Changes</recomp-color>: for a few seconds after you get or spend some."
            "<br /><recomp-color primary>Always</recomp-color>: all the time.",
            { { 0u, "Off", "Off" }, { 1u, "WhenItChanges", "When It Changes" }, { 2u, "Always", "Always" } }, 0u);
        accessibility.add_option_change_callback("cash_counter",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                cash_counter_mode = (int)std::get<uint32_t>(cur);
            });
        // Comfort.
        add_bool("reduce_motion", "Reduce Motion Effects",
            "Turns off the <recomp-color primary>motion blur</recomp-color> (the ghostly trails while Conker is drunk) and the "
            "<recomp-color primary>camera's sway</recomp-color> (it rocks from side to side while he's drunk), which can cause motion sickness.", false, &reduce_motion_on);
        add_bool("pause_unfocused", "Pause When Unfocused",
            "<recomp-color primary>Pauses</recomp-color> the game while you're in another window (after alt-tab or a click elsewhere) and carries "
            "on when you come back.", true, &pause_unfocused_on);
    }

    void describe_controls() {
        using recompinput::GameInput;
        using recompinput::set_game_input_description;
        const char* stick = "Moves Conker, and the cursor in menus.";
        for (GameInput axis : { GameInput::Y_AXIS_POS, GameInput::Y_AXIS_NEG, GameInput::X_AXIS_NEG, GameInput::X_AXIS_POS }) {
            set_game_input_description(axis, stick);
        }
        set_game_input_description(GameInput::A, "Jump (press again in the air to hover with the tail); confirm in menus.");
        set_game_input_description(GameInput::B, "Context-sensitive action, or attack with the current weapon.");
        set_game_input_description(GameInput::Z, "Crouch.");
        set_game_input_description(GameInput::L, "Not used by the game.");
        set_game_input_description(GameInput::R, "Center the camera behind Conker.");
        set_game_input_description(GameInput::START, "Pause; skips some cutscenes.");
        set_game_input_description(GameInput::C_UP, "First-person view.");
        set_game_input_description(GameInput::C_DOWN, "Camera distance.");
        set_game_input_description(GameInput::C_LEFT, "Rotate the camera.");
        set_game_input_description(GameInput::C_RIGHT, "Rotate the camera.");
        for (GameInput pad : { GameInput::DPAD_UP, GameInput::DPAD_DOWN, GameInput::DPAD_LEFT, GameInput::DPAD_RIGHT }) {
            set_game_input_description(pad, "Not used by the game.");
        }
    }
}

namespace {
    // Free Camera, on the General tab with the camera's other settings. It used to be an on/off switch
    // on the Conker tab for the right stick, with the mouse's own switch (Mouse: Turn the Camera, from
    // CBFD-Recompiled) on the General tab: two switches for one camera. Now one, and whatever the two
    // were set to is carried over (read from the files before they're loaded and saved without them).
    bool file_has(const std::filesystem::path& file, const std::string& text) {
        std::ifstream in(file);
        std::stringstream contents;
        contents << in.rdbuf();
        return contents.str().find(text) != std::string::npos;
    }

    void add_free_camera_option(recomp::config::Config& general) {
        const std::filesystem::path folder = recompui::file::get_app_folder_path();
        const std::filesystem::path general_file = folder / "general.json";
        const std::filesystem::path conker_file = folder / "conker.json";
        if (std::filesystem::exists(general_file) && !file_has(general_file, "\"free_camera\"")) {
            if (file_has(conker_file, "\"free_camera\": false")) {
                free_camera_carried = FreeCamera::Off;
            } else if (file_has(general_file, "\"mouse_turns_camera\": \"Off\"")) {
                free_camera_carried = FreeCamera::Stick;
            } else {
                free_camera_carried = FreeCamera::StickAndMouse;
            }
        }
        general.add_enum_option("free_camera", "Free Camera (experimental)",
            "Turn the camera freely around Conker. It stays where you leave it and keeps Conker in view, coming "
            "in toward him instead of going through walls, posts and the floor; the <recomp-color primary>scroll wheel</recomp-color> zooms."
            "<br /><br /><recomp-color primary>Off</recomp-color>: the game's own camera."
            "<br /><recomp-color primary>Right Stick</recomp-color>: the right stick turns it; the mouse only aims."
            "<br /><recomp-color primary>Right Stick and Mouse</recomp-color>: the mouse turns it too (with Mouse: Sensitivity above zero)."
            "<br /><br /><recomp-color primary>C-Left</recomp-color> or <recomp-color primary>C-Right</recomp-color> hands the camera back to the game. "
            "Cutscenes, aiming and special cameras always use the game's own.",
            { { FreeCamera::Off, "Off", "Off" }, { FreeCamera::Stick, "Stick", "Right Stick" },
              { FreeCamera::StickAndMouse, "StickAndMouse", "Right Stick and Mouse" } },
            FreeCamera::StickAndMouse);
        general.add_option_change_callback("free_camera",
            [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
                free_camera_mode = std::get<uint32_t>(cur);
            });
    }
}

void conker::init_settings() {
    std::filesystem::path app_folder = recompui::file::get_app_folder_path();
    if (!app_folder.empty()) {
        std::filesystem::create_directories(app_folder);
    }
    create_conker_tab();
    create_accessibility_tab();
    recompui::config::GeneralTabOptions general{};
    // Rumble strength and the gyro and mouse sensitivities are added by rumble.cpp and
    // look_aim.cpp instead (CBFD-Recompiled), with the same ids, each next to the settings it
    // goes with. Mouse sensitivity defaults to 0, which leaves the mouse and cursor alone.
    general.has_rumble_strength = false;
    general.has_gyro_sensitivity = false;
    general.has_mouse_sensitivity = false;
    recomp::config::Config& general_config = recompui::config::create_general_tab(general);
    conker::rumble::add_options(general_config);
    add_free_camera_option(general_config);
    general_config.add_enum_option("button_prompts", "Button Prompts",
        "What the <recomp-color primary>button pictures</recomp-color> in the speech bubbles show."
        "<br /><br /><recomp-color primary>Automatic</recomp-color>: the keys and mouse buttons you've bound while you play with the keyboard "
        "and mouse, the N64 buttons while you use a controller."
        "<br /><recomp-color primary>Controller</recomp-color>: always the N64 buttons, as in the original."
        "<br /><recomp-color primary>Keyboard and Mouse</recomp-color>: always your keys and mouse buttons.",
        { { conker::ButtonPrompts::Automatic, "Automatic", "Automatic" }, { conker::ButtonPrompts::Controller, "Controller", "Controller" },
          { conker::ButtonPrompts::Keyboard, "Keyboard", "Keyboard and Mouse" } },
        conker::ButtonPrompts::Automatic);
    general_config.add_option_change_callback("button_prompts",
        [](recomp::config::ConfigValueVariant cur, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
            button_prompts_mode = std::get<uint32_t>(cur);
        });
    conker::look_aim::add_options(general_config);
    recompui::config::create_graphics_tab();
    add_extra_graphics_options();
    describe_controls();
    recompui::config::create_controls_tab();
    recompui::config::create_sound_tab();
    conker::sound::add_volume_options();
    recompui::config::create_mods_tab();
    recompui::config::finalize();
    if (free_camera_carried.has_value()) {
        recomp::config::Config& general = recompui::config::get_general_config();
        general.update_option_value("free_camera", (uint32_t)*free_camera_carried);
        general.save_config();
    }
    enforce_experience();
    if (std::getenv("CONKER_TEST_CHANGE") != nullptr) {
        test_changes();
    }
}

// The General tab's Camera: Invert Turning and Camera: Turning Speed (look_aim.cpp, from
// CBFD-Recompiled), which the Free Camera follows too (the turning speed: its right stick).
bool conker::camera_inverted() {
    auto value = recompui::config::get_general_config().get_option_value("camera_invert_turning");
    const uint32_t* v = std::get_if<uint32_t>(&value);
    return v != nullptr && (*v == 1 || *v == 3); // Invert X, Invert Both
}

bool conker::camera_tilt_inverted() {
    auto value = recompui::config::get_general_config().get_option_value("camera_invert_turning");
    const uint32_t* v = std::get_if<uint32_t>(&value);
    return v != nullptr && (*v == 2 || *v == 3); // Invert Y, Invert Both
}

// The General tab's Camera: Field of View (look_aim.cpp, from CBFD-Recompiled V0.1.5).
float conker::camera_field_of_view() {
    auto value = recompui::config::get_general_config().get_option_value("camera_field_of_view_degrees");
    const double* v = std::get_if<double>(&value);
    return v != nullptr ? (float)*v : 50.0f;
}

float conker::camera_turn_speed() {
    auto value = recompui::config::get_general_config().get_option_value("camera_turn_speed");
    const double* v = std::get_if<double>(&value);
    return v != nullptr ? (float)(*v / 100.0) : 1.0f;
}

// Camera: Turning Response (look_aim.cpp): Direct turns the Free Camera without easing (issue #32).
bool conker::camera_turn_direct() {
    auto value = recompui::config::get_general_config().get_option_value("camera_turn_response");
    const uint32_t* v = std::get_if<uint32_t>(&value);
    return v != nullptr && *v == 1; // Direct
}

bool conker::free_camera_enabled() {
    return free_camera_mode != (uint32_t)FreeCamera::Off;
}

bool conker::free_camera_mouse() {
    return free_camera_mode == (uint32_t)FreeCamera::StickAndMouse;
}

conker::crosshair::Style conker::crosshair::style() {
    return (Style)crosshair_style.load();
}

conker::crosshair::Color conker::crosshair::color() {
    return (Color)crosshair_color.load();
}

bool conker::crosshair::enabled() {
    return crosshair_on;
}

// Testing aid: CONKER_SKIP_INTRO=1 skips it whatever the setting.
uint32_t conker::launcher_poster() {
    return launcher_poster_choice;
}

bool conker::skip_intro() {
    static const bool forced = std::getenv("CONKER_SKIP_INTRO") != nullptr;
    return (skip_intro_enabled && !conker::christmas::keeps_opening()) || forced;
}

bool conker::model_detail::always_highest() {
    return conker_detail_highest.load();
}

bool conker::fps_counter::enabled() {
    return graphics_value(extra::show_fps) == 1;
}

bool conker::qol::saving_icon() { return saving_icon_on; }
bool conker::qol::pause_unfocused() { return pause_unfocused_on; }
bool conker::qol::skip_any_cutscene() { return skip_cutscene_on; }
bool conker::qol::toggle_r_look() { return toggle_r_on; }
bool conker::qol::toggle_crouch() { return toggle_z_on; }
bool conker::qol::reduce_motion() { return reduce_motion_on; }
bool conker::qol::always_show_hud() { return always_hud_on; }
int conker::qol::cash_counter() { return cash_counter_mode; }
bool conker::qol::ledge_grab() { return ledge_grab_on; }
bool conker::photo::enabled() { return photo_mode_on; }
bool conker::qol::invert_swimming() { return invert_swimming_on; }
int conker::qol::longer_breath() { return longer_breath_mode; }
bool conker::qol::air_meter() { return air_meter_on; }
int conker::qol::walk_button() { return walk_button_mode; }
bool conker::qol::longer_spin() { return longer_spin_on; }

conker::ButtonPrompts conker::button_prompts() {
    return (conker::ButtonPrompts)button_prompts_mode.load();
}
