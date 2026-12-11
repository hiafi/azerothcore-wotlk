/*
 * mod-dungeon-bosses, Blackfathom Deeps D3: Lady Sarevess (4831), pure half (no engine headers;
 * tests/blackfathom_deeps_lady_sarevess_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D3 fills it.
 * Build spec docs/dungeons/blackfathom-deeps-rework.md (Lady Sarevess's section), handoff section 3.5 D3 digest,
 * 3.6, 3.8, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsSarevess (221120-221179), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/lady_sarevess.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsSarevess (940-959): the same numbers G1
 *             registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LADY_SAREVESS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LADY_SAREVESS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <cstdint>

namespace LadySarevess
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsSarevess;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 940, 959 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_SAREVESS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_SAREVESS;
    inline constexpr char kKey[] = "sarevess";     // the log key and `.dbtest bfd sarevess`

    // D3: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum LadySarevessSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D3: TAG_<NAME> = kTagBlock.first + n.
    enum LadySarevessTags : std::uint32_t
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
