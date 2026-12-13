/*
 * mod-dungeon-bosses, Razorfen Downs D1: The Idol (slot 4: the controller on Belnistrasz 8516, the waves, Plaguemaw the
 * Rotting 7356), pure half (no engine headers; tests/razorfen_downs_the_idol_test.cpp). The stub WP-S0 pre-wired
 * (handoff section 3.2); D1 fills it. Build spec docs/dungeons/razorfen-downs-rework.md (The Idol), handoff section 3.5
 * D1 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsIdol (221600-221699), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/the_idol.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsIdol (1060-1079; 1070-1079 the heroic half): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesIdol 301970-301975 (Patron, Flamecaller, Captain, Chef, the oven and mouth triggers)
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is IdolArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_IDOL_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_IDOL_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstdint>

namespace Idol
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsIdol;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsIdol;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_IDOL;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_BELNISTRASZ;
    inline constexpr char kKey[] = "idol";                  // the log key and `.dbtest rfd idol`
    inline constexpr std::uint32_t kPlaguemawEntry = RazorfenDownsRework::NPC_PLAGUEMAW;
    // The controller's DoAction: Plaguemaw's death (his AI tells the controller; it writes slot 4 DONE).
    inline constexpr std::int32_t kActionPlaguemawDied = 1;

    // D1: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum IdolSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D1: TAG_<NAME> = kTagBlock.first + n.
    enum IdolTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kPlaguemaw;
    }
}

#endif
