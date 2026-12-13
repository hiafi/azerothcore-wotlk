/*
 * mod-dungeon-bosses, Razorfen Downs D2: Tuten'kash (7355), pure half (no engine headers;
 * tests/razorfen_downs_tutenkash_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D2 fills it. Build spec
 * docs/dungeons/razorfen-downs-rework.md (Tuten'kash), handoff section 3.5 D2 digest, 3.6, 3.8, 3.9, 3.11 and section
 * 10.
 *
 *   Spells    the WP's ids, inside kSpellsTutenkash (221700-221759), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/tutenkash.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsTutenkash (1080-1099): the same numbers G1 registers
 *             for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesTutenkash 301976-301978 (the strand anchor, two stalkers)
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is TutenkashArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_TUTENKASH_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_TUTENKASH_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstdint>

namespace Tutenkash
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsTutenkash;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsTutenkash;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_TUTENKASH;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_TUTENKASH;
    inline constexpr char kKey[] = "tutenkash";             // the log key and `.dbtest rfd tutenkash`

    // D2: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum TutenkashSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D2: TAG_<NAME> = kTagBlock.first + n.
    enum TutenkashTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kTutenkash;
    }
}

#endif
