/*
 * mod-dungeon-bosses, Sunken Temple D6: the Shade of Eranikus (5709), pure half (no engine headers;
 * tests/sunk_shade_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D6 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D6 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsShade (224060-224159), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/shade_of_eranikus.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsShade (1510-1529)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesShade 302160-302174
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_OF_ERANIKUS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_OF_ERANIKUS_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace ShadeOfEranikus
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsShade;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsShade;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesShade;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_SHADE;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_SHADE_OF_ERANIKUS;
    inline constexpr char kKey[] = "shade";                 // the log key and `.dbtest sunk shade`

    // D6: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum ShadeOfEranikusSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D6: TAG_<NAME> = kTagBlock.first + n.
    enum ShadeOfEranikusTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kShade;
    }
}

#endif
