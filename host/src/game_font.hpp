#pragma once
#include <cstdint>
#include <vector>

namespace conker {
    // The letters of the game's speech bubbles, traced from the game's memory into a TrueType font called "Conker Bubble"
    // (capitals only: small letters give the capitals, as in the game). Empty if they aren't there. The player's own
    // copy of the game is where they come from: nothing is stored with ours.
    // With `marker` they're drawn with a fatter pen, as in the green words of the pause menu's rings (QUIT, CONT..), and
    // the font is "Conker Marker".
    std::vector<uint8_t> trace_game_font(const uint8_t* rdram, bool marker = false);
}
