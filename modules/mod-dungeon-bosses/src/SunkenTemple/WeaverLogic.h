/*
 * mod-dungeon-bosses, Sunken Temple D2: Weaver (5720), pure half (no engine headers;
 * tests/sunk_weaver_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D2 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D2 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsWeaver (223680-223759), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/weaver.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsWeaver (1430-1449)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesWeaver 302130-302134
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WEAVER_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WEAVER_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace Weaver
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsWeaver;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsWeaver;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesWeaver;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_WEAVER;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_WEAVER;
    inline constexpr char kKey[] = "weaver";                // the log key and `.dbtest sunk weaver`

    // D2: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum WeaverSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D2: TAG_<NAME> = kTagBlock.first + n.
    enum WeaverTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kWeaver;
    }
}

#endif
