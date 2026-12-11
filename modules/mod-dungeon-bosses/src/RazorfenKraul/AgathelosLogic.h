/*
 * mod-dungeon-bosses, Razorfen Kraul D6: Agathelos the Raging's pure rules and numbers. WP-S0's stub (handoff section
 * 3.2 item 7); D6 fills it: its spell ids inside kSpellSlice, its script-local enums, its tuning (namespace Tune) and
 * the pure rules its host test (tests/razorfen_kraul_agathelos_test.cpp) covers. Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:782-917). No engine headers.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_AGATHELOS_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_AGATHELOS_LOGIC_H

#include "RazorfenKraulRework.h"
#include <cstdint>

namespace RazorfenKraulAgathelos
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsAgathelos;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_AGATHELOS;
    inline constexpr std::uint32_t kSpellsUsed = 0;     // D6 counts its spells here (static_assert them inside)

    // D6's tuning (rule 24): one line each, `inline constexpr NH<...> kName{ normal, heroic };`.
    namespace Tune
    {
    }
}

#endif
