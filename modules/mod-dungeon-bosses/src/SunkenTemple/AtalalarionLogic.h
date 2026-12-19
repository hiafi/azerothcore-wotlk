/*
 * mod-dungeon-bosses, Sunken Temple D7: Atal'alarion (8580), pure half (no engine headers;
 * tests/sunk_atalalarion_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D7 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D7 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsAtalalarion (224240-224309), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/atalalarion.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsAtalalarion (1540-1559)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesAtalalarion 302190-302194
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ATALALARION_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ATALALARION_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace Atalalarion
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsAtalalarion;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsAtalalarion;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesAtalalarion;
    inline constexpr SunkenTempleRework::IdSlice kGameObjectSlice = SunkenTempleRework::kGameObjectsAtalalarion;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_ATALALARION;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_ATALALARION;
    inline constexpr char kKey[] = "atal";                  // the log key and `.dbtest sunk atal`

    // D7: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum AtalalarionSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D7: TAG_<NAME> = kTagBlock.first + n.
    enum AtalalarionTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kAtalalarion;
    }
}

#endif
