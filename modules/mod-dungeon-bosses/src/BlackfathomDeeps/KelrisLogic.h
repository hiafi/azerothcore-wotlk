/*
 * mod-dungeon-bosses, Blackfathom Deeps D6: Twilight Lord Kelris (4832), pure half (no engine headers;
 * tests/blackfathom_deeps_kelris_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D6 fills it.
 * Build spec docs/dungeons/blackfathom-deeps-rework.md (Twilight Lord Kelris's section), handoff section 3.5 D6 digest,
 * 3.6, 3.8, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsKelris (221300-221359), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/twilight_lord_kelris.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsKelris (1000-1009): the same numbers G1
 *             registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_KELRIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_KELRIS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <cstdint>

namespace Kelris
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsKelris;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 1000, 1009 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_KELRIS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_KELRIS;
    inline constexpr char kKey[] = "kelris";     // the log key and `.dbtest bfd kelris`

    // D6: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum KelrisSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D6: TAG_<NAME> = kTagBlock.first + n.
    enum KelrisTags : std::uint32_t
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
