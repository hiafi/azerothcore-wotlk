/*
 * mod-dungeon-bosses, Maraudon D7: Landslide (12203), pure half (no engine headers;
 * tests/mara_landslide_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D7 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Landslide), handoff section 3.5 D7 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsLandslide (222690-222759), declared in apps/dbc-tools
 *             source/npcs/maraudon/landslide.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsLandslide (1320-1339): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesLandslide 302076-302083
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_LANDSLIDE_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_LANDSLIDE_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Landslide
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsLandslide;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsLandslide;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesLandslide;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_LANDSLIDE;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_LANDSLIDE;
    inline constexpr char kKey[] = "landslide";             // the log key and `.dbtest mara landslide`

    // D7: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum LandslideSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D7: TAG_<NAME> = kTagBlock.first + n.
    enum LandslideTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kLandslide;
    }
}

#endif
