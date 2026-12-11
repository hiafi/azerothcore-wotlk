/*
 * mod-dungeon-bosses, Blackfathom Deeps D1: Baron Aquanis (12876), pure half (no engine headers;
 * tests/blackfathom_deeps_baron_aquanis_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D1 fills it.
 * Build spec docs/dungeons/blackfathom-deeps-rework.md (Baron Aquanis's section), handoff section 3.5 D1 digest,
 * 3.6, 3.8, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsBaron (221000-221059), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/baron_aquanis.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsBaron (900-919): the same numbers G1
 *             registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_BARON_AQUANIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_BARON_AQUANIS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <cstdint>

namespace BaronAquanis
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsBaron;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 900, 919 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_BARON;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_BARON;
    inline constexpr char kKey[] = "baron";     // the log key and `.dbtest bfd baron`

    // D1: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum BaronAquanisSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D1: TAG_<NAME> = kTagBlock.first + n.
    enum BaronAquanisTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7
    }
}

#endif
