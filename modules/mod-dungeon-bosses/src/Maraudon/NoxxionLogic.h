/*
 * mod-dungeon-bosses, Maraudon D1: Noxxion (13282), pure half (no engine headers;
 * tests/mara_noxxion_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D1 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Noxxion), handoff section 3.5 D1 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsNoxxion (222300-222369), declared in apps/dbc-tools
 *             source/npcs/maraudon/noxxion.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsNoxxion (1200-1219): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesNoxxion 302030-302037
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_NOXXION_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_NOXXION_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Noxxion
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsNoxxion;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsNoxxion;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesNoxxion;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_NOXXION;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_NOXXION;
    inline constexpr char kKey[] = "noxxion";               // the log key and `.dbtest mara noxxion`

    // D1: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum NoxxionSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D1: TAG_<NAME> = kTagBlock.first + n.
    enum NoxxionTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kNoxxion;
    }
}

#endif
