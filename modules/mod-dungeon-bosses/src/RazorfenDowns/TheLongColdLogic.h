/*
 * mod-dungeon-bosses, Razorfen Downs D6H: the hard mode The Long Cold (Amnennar, heroic only, human only) and the
 * Coldbringer's Phylactery 301590, pure half (no engine headers; tests/razorfen_downs_the_long_cold_test.cpp). The stub
 * WP-S0 pre-wired (handoff section 3.2); D6H fills it. Build spec docs/dungeons/razorfen-downs-rework.md (The Long
 * Cold), handoff section 3.5 D6H digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsLongCold (221980-222079), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/amnennar_hard_mode.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsLongCold (1170-1189): the same numbers G1 registers
 *             for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesLongCold 301992-301995 (ramp storm, ramp spectre, the landing stalkers). The arming rules
 *             (PhylacteryOpen, LongColdArmAllowed, LongColdPull, LongColdLootLit) are the instance's, in
 *             RazorfenDownsRework.h; this header consumes them. Engine hooks: AmnennarFight.h
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is AmnennarArena(); the climb is KT-RFD's Climb.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_THE_LONG_COLD_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_THE_LONG_COLD_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstdint>

namespace TheLongCold
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsLongCold;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsLongCold;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_AMNENNAR;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_AMNENNAR;
    inline constexpr char kKey[] = "longcold";              // the log key and `.dbtest rfd longcold`
    inline constexpr std::uint32_t kPhylacteryEntry = RazorfenDownsRework::GO_COLDBRINGERS_PHYLACTERY;
    inline constexpr char kPhylacteryKey[] = "phylactery";   // `.dbtest rfd phylactery`

    // D6H: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum TheLongColdSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D6H: TAG_<NAME> = kTagBlock.first + n.
    enum TheLongColdTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr std::uint32_t kHealth = RazorfenDownsRework::Health::kLongCold;      // section 3.6
    }
}

#endif
