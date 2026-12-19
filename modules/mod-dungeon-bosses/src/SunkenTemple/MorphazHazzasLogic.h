/*
 * mod-dungeon-bosses, Sunken Temple D3: Morphaz (5719) and Hazzas (5722), pure half (no engine headers;
 * tests/sunk_morphaz_hazzas_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D3 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D3 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsPair (223760-223859), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/morphaz_hazzas.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsPair (1450-1469)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesPair 302135-302144
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_MORPHAZ_HAZZAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_MORPHAZ_HAZZAS_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace MorphazHazzas
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsPair;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsPair;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesPair;
    inline constexpr std::uint32_t kSlotMorphaz = SunkenTempleRework::SLOT_MORPHAZ;
    inline constexpr std::uint32_t kSlotHazzas = SunkenTempleRework::SLOT_HAZZAS;
    inline constexpr std::uint32_t kEntryMorphaz = SunkenTempleRework::NPC_MORPHAZ;
    inline constexpr std::uint32_t kEntryHazzas = SunkenTempleRework::NPC_HAZZAS;
    inline constexpr char kKey[] = "pair";                  // the log key and `.dbtest sunk pair`

    // D3: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum MorphazHazzasSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D3: TAG_<NAME> = kTagBlock.first + n.
    enum MorphazHazzasTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kPoolHealth = SunkenTempleRework::Health::kPairPool;
    }
}

#endif
