/*
 * mod-dungeon-bosses, Razorfen Downs D3: Mordresh Fire Eye (7357), pure half (no engine headers;
 * tests/razorfen_downs_mordresh_fire_eye_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D3 fills it. Build
 * spec docs/dungeons/razorfen-downs-rework.md (Mordresh Fire Eye), handoff section 3.5 D3 digest, 3.6, 3.8, 3.9, 3.11
 * and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsMordresh (221760-221819), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/mordresh_fire_eye.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsMordresh (1100-1119): the same numbers G1 registers
 *             for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesMordresh 301979-301981 (Faithful and Flaming Skeletons, the cluster stalker)
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is MordreshArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_MORDRESH_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_MORDRESH_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstdint>

namespace Mordresh
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsMordresh;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsMordresh;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_MORDRESH;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_MORDRESH;
    inline constexpr char kKey[] = "mordresh";              // the log key and `.dbtest rfd mordresh`

    // D3: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum MordreshSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D3: TAG_<NAME> = kTagBlock.first + n.
    enum MordreshTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kMordresh;
    }
}

#endif
