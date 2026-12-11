/*
 * mod-dungeon-bosses, Razorfen Kraul D7: Blind Hunter's pure rules and numbers. WP-S0's stub (handoff section 3.2 item
 * 7); D7 fills it: its spell ids inside kSpellSlice, its script-local enums, its tuning (namespace Tune) and the pure
 * rules its host test (tests/razorfen_kraul_blind_hunter_test.cpp) covers. Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:919-972). No engine headers.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_BLINDHUNTER_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_BLINDHUNTER_LOGIC_H

#include "RazorfenKraulRework.h"
#include <cstdint>

namespace RazorfenKraulBlindHunter
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsBlindHunter;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_BLIND_HUNTER;
    inline constexpr std::uint32_t kSpellsUsed = 0;     // D7 counts its spells here (static_assert them inside)

    // D7's tuning (rule 24): one line each, `inline constexpr NH<...> kName{ normal, heroic };`.
    namespace Tune
    {
    }
}

#endif
