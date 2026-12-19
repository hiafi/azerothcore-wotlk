/*
 * mod-dungeon-bosses, Sunken Temple D4: Jammal'an (5710) and Ogom (5711), pure half (no engine headers;
 * tests/sunk_jammalan_ogom_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D4 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D4 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsJammalan (223860-223959), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/jammalan_ogom.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsJammalan (1470-1489)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesJammalan 302145-302149
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_JAMMALAN_OGOM_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_JAMMALAN_OGOM_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace JammalanOgom
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsJammalan;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsJammalan;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesJammalan;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_JAMMALAN;     // both; DONE at the second death
    inline constexpr std::uint32_t kEntryJammalan = SunkenTempleRework::NPC_JAMMALAN;
    inline constexpr std::uint32_t kEntryOgom = SunkenTempleRework::NPC_OGOM;
    inline constexpr std::uint32_t kCreditSpell = SunkenTempleRework::SPELL_JAMMALAN_CREDIT;   // the instance casts it
    inline constexpr char kKey[] = "jammalan";              // the log key and `.dbtest sunk jammalan`

    // D4: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum JammalanOgomSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D4: TAG_<NAME> = kTagBlock.first + n.
    enum JammalanOgomTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kEachHealth =
            SunkenTempleRework::Health::kJammalanOgomEach;
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kSurvivorHealth =
            SunkenTempleRework::Health::kJammalanOgomSurvivor;
    }
}

#endif
