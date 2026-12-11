/*
 * mod-dungeon-bosses, Razorfen Kraul D8: Charlga Razorflank's pure rules and numbers. WP-S0's stub (handoff section 3.2
 * item 7); D8 fills it: its spell ids inside kSpellSlice, its script-local enums, its tuning (namespace Tune) and the
 * pure rules its host test (tests/razorfen_kraul_charlga_test.cpp) covers. Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:974-1171). No engine headers.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_LOGIC_H

#include "RazorfenKraulRework.h"
#include <cstdint>

namespace RazorfenKraulCharlga
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsCharlga;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_CHARLGA;
    inline constexpr std::uint32_t kSpellsUsed = 0;     // D8 counts its spells here (static_assert them inside)

    // The encounter's stage number (CharlgaFight.h Stage): 0 on normal, heroic and a plain pull; the hard mode's
    // stages 1 to 3 are D8H's (CharlgaHardModeLogic.h).
    inline constexpr std::uint32_t kStagePlain = 0;

    // D8's tuning (rule 24): one line each, `inline constexpr NH<...> kName{ normal, heroic };`.
    namespace Tune
    {
    }
}

#endif
