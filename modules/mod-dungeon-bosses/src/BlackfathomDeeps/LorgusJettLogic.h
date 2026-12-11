/*
 * mod-dungeon-bosses, Blackfathom Deeps D5: Lorgus Jett (12902), pure half (no engine headers;
 * tests/blackfathom_deeps_lorgus_jett_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D5 fills it.
 * Build spec docs/dungeons/blackfathom-deeps-rework.md (Lorgus Jett's section), handoff section 3.5 D5 digest,
 * 3.6, 3.8, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsLorgus (221240-221299), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/lorgus_jett.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsLorgus (980-999): the same numbers G1
 *             registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LORGUS_JETT_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LORGUS_JETT_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <cstdint>

namespace LorgusJett
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsLorgus;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 980, 999 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_LORGUS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_LORGUS;
    inline constexpr char kKey[] = "lorgus";     // the log key and `.dbtest bfd lorgus`

    // D5: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum LorgusJettSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D5: TAG_<NAME> = kTagBlock.first + n.
    enum LorgusJettTags : std::uint32_t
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
