/*
 * mod-dungeon-bosses, Sunken Temple D1: Dreamscythe (5721), pure half (no engine headers;
 * tests/sunk_dreamscythe_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D1 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D1 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsDreamscythe (223600-223679), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/dreamscythe.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsDreamscythe (1410-1429)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesDreamscythe 302125-302129
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DREAMSCYTHE_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DREAMSCYTHE_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace Dreamscythe
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsDreamscythe;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsDreamscythe;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesDreamscythe;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_DREAMSCYTHE;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_DREAMSCYTHE;
    inline constexpr char kKey[] = "dreamscythe";           // the log key and `.dbtest sunk dreamscythe`

    // D1: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum DreamscytheSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D1: TAG_<NAME> = kTagBlock.first + n.
    enum DreamscytheTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kDreamscythe;
    }
}

#endif
