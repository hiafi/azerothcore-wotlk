/*
 * mod-dungeon-bosses, Maraudon D2: Razorlash (12258), pure half (no engine headers;
 * tests/mara_razorlash_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D2 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Razorlash), handoff section 3.5 D2 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsRazorlash (222370-222439), declared in apps/dbc-tools
 *             source/npcs/maraudon/razorlash.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsRazorlash (1220-1239): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesRazorlash 302038-302045
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_RAZORLASH_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_RAZORLASH_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Razorlash
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsRazorlash;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsRazorlash;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesRazorlash;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_RAZORLASH;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_RAZORLASH;
    inline constexpr char kKey[] = "razorlash";             // the log key and `.dbtest mara razorlash`

    // D2: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum RazorlashSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D2: TAG_<NAME> = kTagBlock.first + n.
    enum RazorlashTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kRazorlash;
    }
}

#endif
