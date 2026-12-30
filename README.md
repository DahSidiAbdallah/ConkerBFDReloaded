<p align="center"><img src="docs/logo.png" width="420" alt="Conker's Bad Fur Day: Reloaded"></p>
<p align="center"><a href="https://recomplauncher.com/game/conkerbfdreloaded"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
&nbsp;
<a href="https://quiverlauncher.com/apps/conker-s-bad-fur-day-conkerbfdreloaded"><img alt="Available on Quiver" src="https://quiverlauncher.com/badges/available-on-quiver.png" height="48"></a></p>

<h1 align="center">Conker's Bad Fur Day: Reloaded</h1>


<p align="center"><b>A native PC port of Conker's Bad Fur Day for Windows, Linux and Steam Deck. Runs natively, without an emulator.</b></p>

<p align="center">
<a href="https://conkerbfdreloaded.dahmedvall95.workers.dev"><b>Website</b></a> |
<a href="https://github.com/DahSidiAbdallah/ConkerBFDReloaded/releases/latest"><b>Download</b></a> |
<a href="https://github.com/DahSidiAbdallah/ConkerBFDReloaded/discussions"><b>Discussions</b></a> |
<a href="#features">Features</a> |
<a href="#install">Install and play</a> |
<a href="#hd-icons-texture-pack">HD Icons</a> |
<a href="#faq">FAQ</a> |
<a href="#known-issues">Help</a> |
<a href="#building">Building</a> |
<a href="#credits">License + Credits</a>
</p>

Conker's Bad Fur Day: Reloaded is an unofficial native PC port of **Conker's Bad Fur Day**, the 2001 Nintendo 64 game. The game's code is **statically recompiled** with [N64: Recompiled](https://github.com/N64Recomp/N64Recomp) and drawn with [RT64](https://github.com/rt64/rt64), so it runs at full speed with widescreen, high frame rates, and mouse, keyboard and controller support.

**Prefer the original?** Set the switch on the **Conker** tab to **Classic**: 4:3, 30 fps, and the N64 game's own camera, lighting and controls—just at a higher resolution. **Modern** turns on everything new, and **Custom** lets you choose each option yourself.

Built on [CBFD-Recompiled](https://github.com/sciaschi/CBFD-Recompiled) by Sean Ciaschi.

> [!IMPORTANT]
> This repository and its releases **do not include any game files**. You need your own copy of the US ROM: `Conker's Bad Fur Day (USA).z64` (SHA-1 `4cbadd3c4e0729dec46af64ad018050eada4f47a`).

> [!NOTE]
> Several features—including the free camera, twin-stick aiming, Photo Mode, Hold to Skip and the new graphics effects—are experimental and can be turned on or off individually.

## Features

### What Reloaded adds

**Picture & Widescreen**
- Widescreen with no black bars across gameplay, menus, the pause screen, cutscenes and screen effects (like the circle wipe and eyelids in It's War)
- Cameras adjusted in 4:3-framed shots so nothing important gets cut off
- High frame rates up to your display's refresh rate, while keeping game logic at 30 fps so Conker handles identically
- Accurate lighting checked scene by scene against an N64 emulator, restored shiny reflections (Rareware gold logo, bottles in the bar), seamless menus and optional smooth per-pixel shading

**Camera & Controls**
- Free camera (experimental): right stick or mouse, stays where you point it, avoids walls/floors, smooth or direct turning response, and near/middle/far zoom (right-stick click or mouse wheel)
- Twin-stick aiming (experimental): Swap Sticks, Move While Shooting (shotgun), Face Where the Camera Looks, and optional Lock-On
- Aiming crosshair for straight-shooting guns (dot, cross or circle, customizable colour)
- Mouse aiming and camera, gyro aiming on supported controllers, bindable mouse buttons, and dynamic keyboard button prompts in speech bubbles and menus
- Built-in support for N64 controllers and adapters (raphnet, Mayflash, Hyperkin, Switch Online N64, 8BitDo 64), rumble, and multiple controllers for multiplayer

**Graphics Effects (experimental)**
- **Richer World:** depth in walls and floors, grass, drifting clouds and dust in the air *(off by default)*
- **Rounded Models:** rounder characters and objects where the N64 had flat pieces *(off by default; works in split screen)*
- **Fur:** real hairs on Conker and furry characters *(off by default)*
- **Sharper Textures:** the game's own textures redrawn with clean outlines *(off by default; works in split screen)*
- **Real Sunlight:** one sun outdoors with 3D cloud skies in the big outdoor areas *(off by default)*
- **Shadows, Ambient Occlusion, Reflections, Light Glow, Depth of Field and Motion Blur** *(on in Modern)*

**Quality of Life & Extras**
- **Hold to Skip Cutscenes** (experimental): hold L on any cutscene, even the first time, with a fill ring so you don't skip by accident
- **Skip Intro:** go straight to the bar menu
- **Photo Mode** (experimental): press **P** (or hold **L** + **D-pad Down**) to freeze the game, move the camera, pose Conker, change his face, swap hats/items, and add lens, tilt, filter and vignette effects. Saves full-size pictures to your `Photos` folder
- Autosave icon while saving, **Show Cash** HUD option, separate Music / SFX / Speech volumes, **Conker's Detail** (always highest-LOD model), pause on alt-tab
- **Launcher Poster:** pick from 10 designs or random each start
- **Christmas theme:** active Dec 18–Jan 3, all year, or off

**Accessibility**
- Toggle instead of hold for R-Look and crouch, walk with L (hold or toggle)
- **Ledge Grab** when walking off ledges or coming up short on a jump
- Invert swimming, longer breath with an underwater air meter, longer tail spin, health always on screen
- Option to turn off motion blur and drunken sway

**Mods, Texture Packs & Translations**
- RT64 texture packs (`.rtz`) and N64Recomp mods (`.nrm`) via the Mods menu, toggleable while playing
- Support for ROM hacks that keep the game's code: Original, Uncensored, French, German, Russian and Brazilian Portuguese *(experimental)* (pickable in the launcher)

### Classic or Modern

One switch on the **Conker** tab:
- **Classic** stays faithful to the N64 (4:3, 30 fps, original camera, lighting and controls, only at a higher resolution).
- **Modern** enables widescreen, display refresh rate, smooth textures/shading, free camera, twin-stick aiming, crosshair, Skip Intro, Hold to Skip, Ledge Grab, Longer Tail Spin, air meter and keyboard prompts.
- **Custom** is every switch your own way. Changing one that Classic or Modern decides switches to Custom by itself.

## Install

You need:

- **Windows:** Windows 10 or 11 (64-bit) and a graphics card with DirectX 12 or Vulkan
- **Linux:** 64-bit distro with glibc 2.35+ (Ubuntu 22.04+, Fedora 36+, Debian 12+), Vulkan driver, SDL2, GTK 3 and FreeType
- Your own US ROM: `Conker's Bad Fur Day (USA).z64` (SHA-1 `4cbadd3c4e0729dec46af64ad018050eada4f47a`)
- Or install and keep it up to date with [RecompLauncher](https://recomplauncher.com/game/conkerbfdreloaded) or [Quiver](https://quiverlauncher.com/apps/conker-s-bad-fur-day-conkerbfdreloaded).

Then:

1. Download the `Windows.zip` or `Linux.tar.gz` from the [releases page](https://github.com/DahSidiAbdallah/ConkerBFDReloaded/releases/latest).
2. Unzip it anywhere and run `ConkerBFDReloaded` (`.exe` on Windows).
3. Choose your ROM when prompted (it is remembered afterward).
4. In the settings, go to the **Conker** tab and choose **Classic** or **Modern**.

**Steam Deck:** Extract the Linux build in desktop mode, right-click `ConkerBFDReloaded` and choose **Add to Steam**. Click the right stick to zoom the free camera.

If the game crashes on startup, update your graphics drivers first.

### NixOS

The flake installs the released Linux build (`x86_64-linux` only). You still need your own ROM. To try it without installing:

```console
nix run github:DahSidiAbdallah/ConkerBFDReloaded
```

To install it, add the input to your NixOS flake:

```nix
inputs.conkerbfdreloaded = {
  url = "github:DahSidiAbdallah/ConkerBFDReloaded";
  inputs.nixpkgs.follows = "nixpkgs";
};
```

Then add the package in a module that receives `inputs`:

```nix
environment.systemPackages = [
  inputs.conkerbfdreloaded.packages.${pkgs.stdenv.hostPlatform.system}.default
];
```

Start it from the app menu or with `conkerbfdreloaded`. With `--rom`, give the ROM's full path.

## HD Icons Texture Pack

An optional pack for the English version that sharpens the 2D HUD, pause screen, menu buttons, titles, bar signs and chapter names. Built from [GameBeast92's 4K Ultimate Texture Pack](https://github.com/GameBeast92/Conker-s-Bad-Fur-Day-4k-Ultimate-Texture-Pack) (modified under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)) with original colours and shapes restored.

Download `ConkerBFDReloaded-HD-Icons` (`.rtz`) from the [Releases](https://github.com/DahSidiAbdallah/ConkerBFDReloaded/releases) page, then install it in-game via **Mods > Install Mods**. Turn it off for translations—for French, use `ConkerBFDReloaded-HD-Icons-French` instead.

## Playing in French

The French translation by **Corrigo** (text) and **Djipi** (graphics) works with their permission:

1. Download the patch from [emulation64.fr](http://www.emulation64.fr/) and apply `ConkerFR1-3.bps` to your US ROM using a patcher such as [Rom Patcher JS](https://www.marcrobledo.com/RomPatcher.js/).
2. Pick the patched ROM with **ROM** in the launcher (it will show **ROM: French**).
3. Install `ConkerBFDReloaded-HD-Icons-French` instead of HD Icons.

German works the same way with the [ConkerDeutschMod](https://github.com/niehoff90/ConkerDeutschMod) patch, and so does the Brazilian Portuguese translation (experimental) by **João13**, **Mumm-Ra** and **By FTR**. No ROMs or patched ROMs are shared here.

## FAQ

- **What is static recompilation?** The N64 game's code is translated into a native PC program ahead of time instead of emulated while you play. See [N64: Recompiled](https://github.com/N64Recomp/N64Recomp).
- **Where are my saves and settings?** Windows: `%LOCALAPPDATA%\ConkerBFDReloaded` · Linux: `~/.config/ConkerBFDReloaded`.
- **Can I use my emulator save?** Yes. Copy your N64 EEPROM save (e.g. a `.eep` from Project64) into the `saves` folder as `conker.n64.us.1.0.bin` (back up the existing one first).
- **The ROM picker doesn't show up on Linux.** Launch once from a terminal with `./ConkerBFDReloaded --rom /path/to/conker.z64`. It is remembered after that.

## Known issues

- **Ledge Grab** catches straight edges, not corner tips, and can occasionally catch slanted surfaces like stairs.
- **Move While Shooting** works with the shotgun only; Conker's legs keep the shooting pose while walking (the game has no walk-and-shoot animation).
- **HD Icons (French)** is missing about 40 story-moment pictures.
- **Uncensored ROM:** a few lines remain bleeped (in the hack itself). In Bat's Tower (cog) and It's War (Sergeant on the beach), lip-sync data is missing and a couple of lines stop early. The original ROM is unaffected.
- **Photo Mode** (experimental): freezing mid-yo-yo can leave an orange string behind, and some hats/items sit oddly in certain poses.
- **Light Glow:** lava only lights its surroundings in the lava arena so far.
- **Still being tested:** Linux on real hardware, frame rates above 60, rumble, gyro, multiplayer, Face Where the Camera Looks with the shotgun, and the German, Russian and Brazilian Portuguese translations.

Found a bug? Please [open an issue](https://github.com/DahSidiAbdallah/ConkerBFDReloaded/issues) with what you were doing and a screenshot if possible. For ideas and feedback, head to [Discussions](https://github.com/DahSidiAbdallah/ConkerBFDReloaded/discussions).

## Building

Want to help? See [CONTRIBUTING.md](CONTRIBUTING.md).

You need the ROM in this folder as `conker.z64`, [mkst/conker](https://github.com/mkst/conker) (commit `3adf229`) built into `conker/`, and [N64Recomp](https://github.com/N64Recomp/N64Recomp) (commit `ffb39cd`, with `patches/n64recomp.patch` then `patches/n64recomp_conker.patch` applied) built into `N64Recomp/`.

1. `tools/prepare_game.sh` prepares the game code for translation.
2. `tools/rebuild_all.sh --force` translates it into `recomp/out`. On Windows (with WSL for this step), it also builds `ConkerBFDReloaded.exe` with Visual Studio 2022, CMake and Ninja after `host/setup_deps.bat`.
3. On Linux, run `tools/setup_deps.sh`, then `tools/build_linux.sh` (requires GCC 13+ or Clang, CMake, Ninja, and SDL2, GTK 3, FreeType, X11 and Vulkan dev packages).

| Folder | What's in it |
|---|---|
| `host/` | The program: source in `src/`, menu art and fonts in `assets/`, Windows build scripts. |
| `recomp/` | How the game gets translated: `conker.toml` (N64Recomp settings and hooks). |
| `patches/` | Changes to N64Recomp, N64ModernRuntime, RT64 and RecompFrontend. |
| `tools/` | Build scripts, texture pack tools (`textures/`) and test tools (`testing/`). |

## Legal

*Conker's Bad Fur Day* is © Rare / Microsoft. This is an unofficial fan project. It is not affiliated with or endorsed by Rare, Microsoft or Nintendo, and it does not include any of the game's data.

## Credits

Made by **dahmedvall95**, built on the work of:

- [CBFD-Recompiled](https://github.com/sciaschi/CBFD-Recompiled) by Sean Ciaschi (MIT, see `recomp/THIRD_PARTY_LICENSE`): mouse and gyro aiming, rumble, Swap Sticks, Lock-On, Conker's Detail, controller support and many fixes.
- [mkst/conker](https://github.com/mkst/conker), the Conker decompilation.
- [N64Recomp, N64ModernRuntime and RecompFrontend](https://github.com/N64Recomp) by Wiseguy and contributors.
- [RT64](https://github.com/rt64/rt64) by Darío and contributors, the renderer.
- [GameBeast92's 4K Ultimate Texture Pack](https://github.com/GameBeast92/Conker-s-Bad-Fur-Day-4k-Ultimate-Texture-Pack) (CC BY 4.0), behind the HD Icons pack and menu pill buttons (modified).
- **Corrigo** and **Djipi** ([emulation64.fr](http://www.emulation64.fr/)) for the French translation, used with permission.
- The [Conker Wiki](https://conker.fandom.com/) for some N64 screenshots in the launcher's posters.
- GLideN64 and Rice Video, whose texture fingerprints match texture packs.
- Fonts: Inter, Noto Emoji, Luckiest Guy, Coming Soon, Poppins (SIL Open Font License) and PromptFont.

## License

The project's own code is MIT (see [`LICENSE`](LICENSE)); third-party parts keep their own licenses, noted in the files. The released program includes [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) (GPL-3.0), so as a whole it is distributed under the GPL-3.0.
