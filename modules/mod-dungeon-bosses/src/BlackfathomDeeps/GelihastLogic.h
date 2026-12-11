/*
 * mod-dungeon-bosses, Blackfathom Deeps D4: Gelihast (6243), pure half (no engine headers;
 * tests/blackfathom_deeps_gelihast_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D4 fills it.
 * Build spec docs/dungeons/blackfathom-deeps-rework.md (Gelihast's section), handoff section 3.5 D4 digest,
 * 3.6, 3.8, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsGelihast (221180-221239), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/gelihast.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsGelihast (960-979): the same numbers G1
 *             registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_GELIHAST_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_GELIHAST_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <cstdint>

namespace Gelihast
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsGelihast;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 960, 979 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_GELIHAST;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_GELIHAST;
    inline constexpr char kKey[] = "gelihast";     // the log key and `.dbtest bfd gelihast`

    // D4: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum GelihastSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D4: TAG_<NAME> = kTagBlock.first + n.
    enum GelihastTags : std::uint32_t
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
