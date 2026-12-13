/*
 * mod-dungeon-bosses, Razorfen Downs D5: Ragglesnout (7354, the rare: no boss slot), pure half (no engine headers;
 * tests/razorfen_downs_ragglesnout_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D5 fills it. Build spec
 * docs/dungeons/razorfen-downs-rework.md (Ragglesnout), handoff section 3.5 D5 digest, 3.6, 3.8, 3.9, 3.11 and section
 * 10.
 *
 *   Spells    the WP's ids, inside kSpellsRagglesnout (221880-221899), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/ragglesnout.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsRagglesnout (1140-1149): the same numbers G1 registers
 *             for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesRagglesnout 301988 (the burst stalker). The roll is the instance's (DATA_RAGGLESNOUT_ROLL, 30%
 *             present); he never rolls
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is RagglesnoutArena() (the nook and the cave to the leash
 * spot).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_RAGGLESNOUT_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_RAGGLESNOUT_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstdint>

namespace Ragglesnout
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsRagglesnout;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsRagglesnout;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_RAGGLESNOUT;
    inline constexpr char kKey[] = "ragglesnout";           // the log key and `.dbtest rfd ragglesnout`

    // D5: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum RagglesnoutSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D5: TAG_<NAME> = kTagBlock.first + n.
    enum RagglesnoutTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kRagglesnout;
    }
}

#endif
