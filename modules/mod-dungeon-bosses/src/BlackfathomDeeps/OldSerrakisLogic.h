/*
 * mod-dungeon-bosses, Blackfathom Deeps D7: Old Serra'kis (4830), pure half (no engine headers;
 * tests/blackfathom_deeps_old_serrakis_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D7 fills it.
 * Build spec docs/dungeons/blackfathom-deeps-rework.md (Old Serra'kis's section), handoff section 3.5 D7 digest,
 * 3.6, 3.8, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsSerrakis (221360-221419), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/old_serrakis.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsSerrakis (1010-1029): the same numbers G1
 *             registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_OLD_SERRAKIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_OLD_SERRAKIS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <cstdint>

namespace OldSerrakis
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsSerrakis;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 1010, 1029 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_SERRAKIS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_SERRAKIS;
    inline constexpr char kKey[] = "serrakis";     // the log key and `.dbtest bfd serrakis`

    // D7: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum OldSerrakisSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D7: TAG_<NAME> = kTagBlock.first + n.
    enum OldSerrakisTags : std::uint32_t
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
