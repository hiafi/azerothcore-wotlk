/*
 * mod-dungeon-bosses, Maraudon D3: Lord Vyletongue (12236), pure half (no engine headers;
 * tests/mara_lord_vyletongue_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D3 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Lord Vyletongue), handoff section 3.5 D3 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsVyletongue (222440-222509), declared in apps/dbc-tools
 *             source/npcs/maraudon/lord_vyletongue.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsVyletongue (1240-1259): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesVyletongue 302046-302053
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_VYLETONGUE_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_VYLETONGUE_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Vyletongue
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsVyletongue;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsVyletongue;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesVyletongue;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_VYLETONGUE;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_VYLETONGUE;
    inline constexpr char kKey[] = "vyletongue";            // the log key and `.dbtest mara vyletongue`

    // D3: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum VyletongueSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D3: TAG_<NAME> = kTagBlock.first + n.
    enum VyletongueTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kVyletongue;
    }
}

#endif
