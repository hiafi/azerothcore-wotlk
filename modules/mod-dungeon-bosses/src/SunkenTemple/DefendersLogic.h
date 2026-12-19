/*
 * mod-dungeon-bosses, Sunken Temple D8: the six statue Defenders (5712-5717), pure half (no engine headers;
 * tests/sunk_defenders_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D8 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D8 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsDefenders (224310-224369), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/defenders.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsDefenders (1570-1589)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesDefenders 302210-302219
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DEFENDERS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DEFENDERS_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace Defenders
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsDefenders;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsDefenders;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesDefenders;
    inline constexpr std::uint32_t kFirstSlot = SunkenTempleRework::SLOT_DEFENDER_FIRST;
    inline constexpr std::uint32_t kLastSlot = SunkenTempleRework::SLOT_DEFENDER_LAST;
    inline constexpr char kKey[] = "defenders";             // the log key and `.dbtest sunk defenders`

    // D8: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum DefendersSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D8: TAG_<NAME> = kTagBlock.first + n.
    enum DefendersTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kStatueDefender;
    }
}

#endif
