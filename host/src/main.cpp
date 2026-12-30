// Conker BFD: Reloaded -- entry point.
//
// Usage: ConkerBFDReloaded [--rom <US ROM>] [--seconds N]
//   --rom PATH   the US ROM (only needed once; it's then kept with the game's data,
//                and the launcher can load one too)
//   --seconds N  skip the launcher, start the game and quit after N seconds of game
//                time (tests; see testing.cpp for fast-forward)
//
// The runtime setup follows CBFD-Recompiled's host (MIT, Sean Ciaschi).

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <thread>
#include <vector>

#ifdef _WIN32
#   include <Windows.h>
#   include <DbgHelp.h>
#endif

#define XXH_INLINE_ALL
#include "xxhash.h"
#include "miniz.h"

extern "C" {
    // segments.c: the US ROM's .game code and .debugger, unpacked, as words.
    extern const size_t conker_game_segment_size;
    extern const uint32_t conker_game_segment[];
    extern const size_t conker_debugger_segment_size;
    extern const uint32_t conker_debugger_segment[];
}

#include "recomp.h"
#include "librecomp/game.hpp"
#include "librecomp/mods.hpp"
#include "librecomp/rsp.hpp"
#include "ultramodern/ultramodern.hpp"
#include "nfd.h"
#include "recompui/program_config.h"
#include "recompui/renderer.h"
#include "util/file.h"

#include "conker.hpp"
#include "version.h"

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);
// The audio microcode, recompiled by RSPRecomp (recomp/audio_ucode.toml).
RspExitReason conker_audio_ucode(uint8_t* rdram, uint32_t ucode_addr);
extern "C" void (*volatile rt64_conker_graphics_lost)(); // RT64 (rt64_buffer_uploader.cpp, patches/rt64_compat.patch)

namespace {
    const std::u8string game_id = u8"conker.n64.us.1.0";
    uint8_t* g_rdram = nullptr;
    std::atomic<uint32_t> vi_count{0};

#ifdef _WIN32
    // On a crash, write where it happened (recompiled functions are named after their
    // N64 address) to crash.log next to the exe.
    LONG WINAPI crash_handler(EXCEPTION_POINTERS* info) {
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::filesystem::path log_path = std::filesystem::path(exe).parent_path() / "crash.log";
        FILE* log = _wfopen(log_path.c_str(), L"a");
        FILE* outs[] = { stderr, log };
        HANDLE process = GetCurrentProcess();
        SymSetOptions(SymGetOptions() | SYMOPT_LOAD_LINES);
        SymInitialize(process, nullptr, TRUE);
        void* frames[32];
        frames[0] = info->ExceptionRecord->ExceptionAddress;
        USHORT count = 1 + CaptureStackBackTrace(0, 31, frames + 1, nullptr);
        alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256];
        SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;
        for (FILE* f : outs) {
            if (f == nullptr) continue;
            std::fprintf(f, "[host] exception 0x%08lX at %p\n", info->ExceptionRecord->ExceptionCode, frames[0]);
            if (info->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && g_rdram != nullptr) {
                uintptr_t fault = (uintptr_t)info->ExceptionRecord->ExceptionInformation[1];
                std::fprintf(f, "[host] %s N64 address 0x%08X\n", info->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading",
                    (uint32_t)(fault - (uintptr_t)g_rdram + 0x80000000u));
            }
            for (USHORT i = 0; i < count; i++) {
                DWORD64 offset = 0;
                if (SymFromAddr(process, (DWORD64)frames[i], &offset, symbol)) {
                    // (The line, where the exe's .pdb is next to it. A caller's address is the one after its call.)
                    IMAGEHLP_LINE64 line = {};
                    line.SizeOfStruct = sizeof(line);
                    DWORD into = 0;
                    if (SymGetLineFromAddr64(process, (DWORD64)frames[i] - (i > 0 ? 1 : 0), &into, &line)) {
                        const char* file = std::strrchr(line.FileName, '\\');
                        std::fprintf(f, "  %s+0x%llx (%s:%lu)\n", symbol->Name, (unsigned long long)offset, file ? file + 1 : line.FileName, line.LineNumber);
                    } else {
                        std::fprintf(f, "  %s+0x%llx\n", symbol->Name, (unsigned long long)offset);
                    }
                } else {
                    std::fprintf(f, "  %p\n", frames[i]);
                }
            }
            std::fflush(f);
        }
        if (log != nullptr) std::fclose(log);
        return EXCEPTION_CONTINUE_SEARCH;
    }
#endif

    // RT64's buffer upload thread (patches/rt64_compat.patch): the graphics driver gave no memory to draw with, as when
    // it was reset or ran out of memory (issue #52). Nothing can be drawn any more, so it's said, in crash.log and in a
    // message, instead of crashing. Saves are written as they're made, so nothing saved is lost.
    void graphics_lost() {
        static std::atomic<bool> told{false};
        if (told.exchange(true)) {
            for (;;) std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        const char* text = "The graphics driver stopped working, or ran out of memory, so the game has to close.\n\n"
            "Your saves are safe. If it happens again: update your graphics driver, lower Settings > Graphics > Resolution, "
            "switch off texture packs, or try another Graphics API there.";
        std::fprintf(stderr, "[host] graphics lost: no memory to upload to\n");
#ifdef _WIN32
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        if (FILE* log = _wfopen((std::filesystem::path(exe).parent_path() / "crash.log").c_str(), L"a")) {
            std::fprintf(log, "[host] graphics lost: the driver gave no memory to upload to (reset, or out of memory)\n");
            std::fclose(log);
        }
        MessageBoxA(nullptr, text, "Conker's Bad Fur Day: Reloaded", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
#else
        std::fprintf(stderr, "%s\n", text);
        std::this_thread::sleep_for(std::chrono::seconds(1)); // (a save being written gets done)
#endif
        std::_Exit(1);
    }

    // Conker runs with the FPU's FR bit set (32 independent float registers), which
    // Rare's hand-written math relies on; the boot code's own write is patched out.
    void set_fr_mode(recomp_context* ctx) {
        cop0_status_write(ctx, ctx->status_reg | 0x04000000);
    }

    void on_thread_create(uint8_t*, recomp_context* ctx) {
        set_fr_mode(ctx);
    }

    void on_init(uint8_t* rdram, recomp_context* ctx) {
        g_rdram = rdram;
        set_fr_mode(ctx);
        conker::register_tlb_code();
        conker::map_tlb_pages(rdram);
        // osCicId, normally left by the boot chip code: Conker's idle thread only
        // starts the main thread when it reads 6105.
        MEM_W(0, (int32_t)0x80000310) = 6105;
        // Game code reads libultra's __osRunningThread directly.
        ultramodern::set_running_thread_variable((int32_t)0x8002BE00);
    }

    RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
        if (task->t.type == M_AUDTASK) {
            return conker_audio_ucode;
        }
        std::fprintf(stderr, "[host] no RSP microcode for task type %u\n", (unsigned)task->t.type);
        return nullptr;
    }

    void on_vi() {
        // CONKER_PROBE=1: every half second, print the game's frame timer and room (debugging).
        static const bool probe = std::getenv("CONKER_PROBE") != nullptr;
        if (probe && g_rdram != nullptr && vi_count % 30 == 0) {
            uint8_t* rdram = g_rdram;
            // The game's heap: what's free in all, and the largest piece (its free list, from D_800380B8).
            uint32_t heap_free = 0, heap_largest = 0;
            auto word = [&](uint32_t address) { uint32_t v = 0; if (address >= 0x80000000u && address < 0x80800000u) std::memcpy(&v, g_rdram + (address - 0x80000000u), 4); return v; };
            uint32_t block = word(0x800380B8);
            for (int i = 0; block != 0 && i < 5000; i++, block = word(block + 0xC)) {
                const uint32_t size = word(block + 8) & 0xFFFFFF;
                heap_free += size;
                heap_largest = std::max(heap_largest, size);
            }
            std::printf("[heap] free %u KB, largest %u KB\n", heap_free / 1024, heap_largest / 1024);
            std::printf("[probe] vi=%u timer=%d room=%08X stream=%d/%d\n", vi_count.load(),
                MEM_W(0, (int32_t)0x800E0A90), (uint32_t)MEM_W(0, (int32_t)0x800BE9F0), MEM_W(0, (int32_t)0x800E0E04),
                (int)MEM_H(0, (int32_t)0x800E0E14));
        }
        ++vi_count;
        conker::frontend::on_vi();
        conker::testing::on_vi(g_rdram);
        conker::save_states::on_vi();
        conker::qol::on_vi();
        if (g_rdram != nullptr) {
            conker::skip_intro_on_vi(g_rdram);
            conker::qol::on_vi_memory(g_rdram);
        }
    }

    std::filesystem::path exe_directory() {
#ifdef _WIN32
        wchar_t buffer[MAX_PATH];
        DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
        if (length > 0 && length < MAX_PATH) {
            return std::filesystem::path(buffer).parent_path();
        }
#endif
        return std::filesystem::current_path();
    }

    // The US ROM, or a ROM hack of it that leaves the game's code alone: the uncensored speech, and
    // translations (French, German, Portuguese...), which change its text, voices, textures and other data.
    //
    // The code is compared as it runs, not as the ROM stores it (as CBFD-Recompiled V0.1.6 does,
    // MIT): .init as it is, .game's code unpacked (it's compressed in the ROM with Rare's "rzip": a
    // hack that changes .game's data recompresses the segment, so its code reads differently in the
    // ROM though it's the same, as in the Russian translation), and .debugger as it is. Everything
    // else (.game's data, the assets) may differ. Before this, a fixed stretch of the ROM had to
    // match, which took in some of the assets past the code: the German translation was refused.
    bool accept_rom(std::span<const uint8_t> rom) {
        if (XXH3_64bits(rom.data(), rom.size()) == conker::us_rom_hash) {
            return true;
        }
        constexpr size_t init_start = 0x40, init_end = 0x2D4B0;  // after the header (a hack may rename it)
        constexpr uint32_t us_init_crc = 0x35984403;
        constexpr size_t game_rzip = 0x42450, game_rzip_end = 0x19EA88;  // compressed .game
        constexpr uint32_t game_xor = 0x8039CCCA;
        constexpr size_t debugger_start = 0x19EA88;
        if (rom.size() < debugger_start + conker_debugger_segment_size) {
            return false;
        }
        if (mz_crc32(MZ_CRC32_INIT, rom.data() + init_start, init_end - init_start) != us_init_crc) {
            // The Brazilian Portuguese translation shows a boot screen of its own first: the entry point jumps to a
            // loader written over a debug message. Neither is ever run here (CBFD-Recompiled, MIT), so .init is
            // compared again with those two left out.
            constexpr size_t entry_start = 0x1000, entry_end = 0x1010, loader_start = 0x2C6B0, loader_end = 0x2C700;
            constexpr uint32_t us_init_crc_without_boot_screen = 0xE6DD4A19;
            mz_ulong crc = mz_crc32(MZ_CRC32_INIT, rom.data() + init_start, entry_start - init_start);
            crc = mz_crc32(crc, rom.data() + entry_end, loader_start - entry_end);
            crc = mz_crc32(crc, rom.data() + loader_end, init_end - loader_end);
            if (crc != us_init_crc_without_boot_screen) {
                return false;
            }
        }
        auto word = [&rom](size_t offset) {
            return (uint32_t(rom[offset]) << 24) | (uint32_t(rom[offset + 1]) << 16) | (uint32_t(rom[offset + 2]) << 8) | rom[offset + 3];
        };
        for (size_t i = 0; i < conker_debugger_segment_size / 4; i++) {
            if (word(debugger_start + i * 4) != conker_debugger_segment[i]) {
                return false;
            }
        }
        // .game's code blocks: a table of their offsets (from its second word, XORed, a 0 ends it),
        // each a 4-byte length and a raw deflate stream of a page of code.
        std::vector<size_t> starts;
        for (size_t entry = game_rzip + 4; entry + 4 <= game_rzip_end; entry += 4) {
            const uint32_t w = word(entry);
            if (w == 0) {
                break;
            }
            starts.push_back(game_rzip + (w ^ game_xor));
        }
        std::vector<uint8_t> code(conker_game_segment_size);
        size_t unpacked = 0;
        for (size_t i = 0; i + 1 < starts.size(); i++) {
            const size_t start = starts[i] + 4, end = starts[i + 1];
            if (end <= start || end > rom.size() || unpacked >= code.size()) {
                return false;
            }
            const size_t size = tinfl_decompress_mem_to_mem(code.data() + unpacked, code.size() - unpacked,
                rom.data() + start, end - start, 0);
            if (size == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED) {
                return false;
            }
            unpacked += size;
        }
        if (unpacked != code.size()) {
            return false;
        }
        for (size_t i = 0; i < code.size() / 4; i++) {
            const uint32_t w = (uint32_t(code[i * 4]) << 24) | (uint32_t(code[i * 4 + 1]) << 16) | (uint32_t(code[i * 4 + 2]) << 8) | code[i * 4 + 3];
            if (w != conker_game_segment[i]) {
                return false;
            }
        }
        return true;
    }
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#ifdef _WIN32
    SetUnhandledExceptionFilter(crash_handler);
#endif
    rt64_conker_graphics_lost = graphics_lost;
    std::filesystem::path rom_path;
    int seconds = 0;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--rom") == 0 && i + 1 < argc) {
            rom_path = argv[++i];
        } else if (std::strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) {
            seconds = std::atoi(argv[++i]);
        } else if (argv[i][0] != '-' && rom_path.empty()) {
            rom_path = argv[i]; // a ROM dropped onto the exe
        }
    }

    // recompui loads assets/ relative to the working directory.
    std::filesystem::current_path(exe_directory());
    recompui::programconfig::set_program_id(u8"ConkerBFDReloaded");
    recomp::register_config_path(recompui::file::get_app_folder_path());
    std::filesystem::create_directories(recomp::get_config_path());

    recomp::GameEntry game{};
    game.rom_hash = conker::us_rom_hash;
    game.accept_rom = accept_rom;
    game.internal_name = "CONKER BFD";
    game.display_name = "Conker's Bad Fur Day";
    game.game_id = game_id;
    game.mod_game_id = "conker";
    game.save_type = recomp::SaveType::Eep16k;
    game.is_enabled = true;
    game.has_compressed_code = true;
    game.decompression_routine = conker::unpacked_rom;
    game.entrypoint_address = (gpr)(int32_t)0x80001000u;
    game.entrypoint = recomp_entrypoint;
    game.on_init_callback = on_init;
    game.thread_create_callback = on_thread_create;
    conker::frontend::init(game);
    recomp::register_game(game);
    conker::register_code_sections();

    // Texture packs (RT64's: an rt64.json listing replacement textures) as mods, in .rtz archives
    // in the mods folder, switched on and off in the Mods menu while playing.
    recomp::mods::ModContentType texture_pack_content{};
    texture_pack_content.content_filename = "rt64.json";
    texture_pack_content.allow_runtime_toggle = true;
    texture_pack_content.on_enabled = [](recomp::mods::ModContext& context, const recomp::mods::ModHandle& mod) {
        recompui::renderer::enable_texture_pack(context, mod);
    };
    texture_pack_content.on_disabled = [](recomp::mods::ModContext&, const recomp::mods::ModHandle& mod) {
        recompui::renderer::disable_texture_pack(mod);
    };
    texture_pack_content.on_reordered = [](recomp::mods::ModContext&) {
        recompui::renderer::trigger_texture_pack_update();
    };
    const recomp::mods::ModContentTypeId texture_pack_type = recomp::mods::register_mod_content_type(texture_pack_content);
    recomp::mods::register_mod_container_type("rtz", { texture_pack_type }, false);

    bool start_directly = seconds > 0;
    if (!rom_path.empty()) {
        recomp::RomValidationError result = recomp::select_rom(rom_path, game_id);
        if (result != recomp::RomValidationError::Good) {
            std::fprintf(stderr, "[host] %s isn't the US ROM of Conker's Bad Fur Day (or a hack of it that keeps its code)\n", rom_path.string().c_str());
            return EXIT_FAILURE;
        }
    } else {
        recomp::check_all_stored_roms();
        if (start_directly && !recomp::is_rom_valid(game_id)) {
            std::fprintf(stderr, "[host] no ROM yet: run once with --rom <path>\n");
            return EXIT_FAILURE;
        }
    }

    std::vector<char*> runtime_argv{ argv[0] };
    if (start_directly) {
        runtime_argv.push_back((char*)"--game");
        runtime_argv.push_back((char*)"conker");
    }

    recomp::Configuration cfg{};
    cfg.argc = (int)runtime_argv.size();
    cfg.argv = runtime_argv.data();
    // Our own numbering (host/CMakeLists.txt).
    cfg.project_version = recomp::Version{ CONKER_VERSION_MAJOR, CONKER_VERSION_MINOR, CONKER_VERSION_PATCH, CONKER_VERSION_SUFFIX };
    cfg.rsp_callbacks.get_rsp_microcode = get_rsp_microcode;
    cfg.audio_callbacks = { conker::sound::queue_samples, conker::sound::frames_remaining, conker::sound::set_frequency };
    cfg.events_callbacks = { on_vi, nullptr };
    conker::frontend::set_callbacks(cfg);

    std::thread timer;
    if (seconds > 0) {
        timer = std::thread([seconds] {
            // Game time (60 screen refreshes a second), or wall time if the game stalls.
            auto give_up = std::chrono::steady_clock::now() + std::chrono::seconds(seconds + 30);
            while (vi_count < (uint32_t)seconds * 60 && std::chrono::steady_clock::now() < give_up) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            std::printf("[host] %d seconds, %u VIs; quitting\n", seconds, vi_count.load());
            ultramodern::quit();
        });
    }

    conker::testing::init();
    recomp::start(cfg);
    NFD_Quit();
    if (timer.joinable()) {
        timer.join();
    }
    return EXIT_SUCCESS;
}
