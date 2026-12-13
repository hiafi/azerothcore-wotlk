/*
 * mod-dungeon-bosses, Razorfen Downs D6: Amnennar the Coldbringer (7358), pure half (no engine headers;
 * tests/razorfen_downs_amnennar_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D6 fills it. Build spec
 * docs/dungeons/razorfen-downs-rework.md (Amnennar the Coldbringer), handoff section 3.5 D6 digest, 3.6, 3.8, 3.9, 3.11
 * and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsAmnennar (221900-221979), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/amnennar_the_coldbringer.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsAmnennar (1150-1169): the same numbers G1 registers
 *             for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesAmnennar 301989-301991 (storm, shadow spectre, the Death and Decay stalker); the stock Frost
 *             Spectre 8585. Hard mode hooks: AmnennarFight.h
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is AmnennarArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_AMNENNAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_AMNENNAR_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstdint>

namespace Amnennar
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsAmnennar;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsAmnennar;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_AMNENNAR;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_AMNENNAR;
    inline constexpr char kKey[] = "amnennar";              // the log key and `.dbtest rfd amnennar`

    // D6: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum AmnennarSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D6: TAG_<NAME> = kTagBlock.first + n.
    enum AmnennarTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kAmnennar;
    }
}

#endif
