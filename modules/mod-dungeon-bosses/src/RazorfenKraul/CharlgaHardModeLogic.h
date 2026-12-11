/*
 * mod-dungeon-bosses, Razorfen Kraul D8H: Our New Allies (The Plagued Well), the hard mode's pure rules and numbers.
 * WP-S0's stub (handoff section 3.2 item 7, section 3.7); D8H fills it: its spell ids inside kSpellSlice (the vial's
 * SpellScript included), its three stages, its tuning (namespace Tune) and the pure rules its host test
 * (tests/razorfen_kraul_charlga_hard_mode_test.cpp) covers. Build spec docs/dungeons/razorfen-kraul-rework.md
 * (S:1077-1119, 1149-1171). The package runs inside Charlga's AI through CharlgaFight.h. No engine headers.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_HARD_MODE_LOGIC_H

#include "RazorfenKraulRework.h"
#include <cstdint>

namespace RazorfenKraulAllies
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsOurNewAllies;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_OUR_NEW_ALLIES;
    inline constexpr std::uint32_t kSpellsUsed = 0;     // D8H counts its spells here (static_assert them inside)

    // The package's stages on CharlgaFight::Stage (0 is the plain fight, CharlgaLogic.h kStagePlain).
    inline constexpr std::uint32_t kStageFirst = 1;
    inline constexpr std::uint32_t kStageLast = 3;

    // D8H's tuning (rule 24): one line each, `inline constexpr NH<...> kName{ normal, heroic };`.
    namespace Tune
    {
    }
}

#endif
