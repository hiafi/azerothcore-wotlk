/*
 * mod-dungeon-bosses, Maraudon D8: Tinkerer Gizlock (13601), pure half (no engine headers;
 * tests/mara_gizlock_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D8 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Tinkerer Gizlock), handoff section 3.5 D8 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsGizlock (222760-222829), declared in apps/dbc-tools
 *             source/npcs/maraudon/tinkerer_gizlock.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsGizlock (1340-1359): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesGizlock 302084-302091
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_GIZLOCK_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_GIZLOCK_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Gizlock
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsGizlock;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsGizlock;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesGizlock;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_GIZLOCK;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_GIZLOCK;
    inline constexpr char kKey[] = "gizlock";               // the log key and `.dbtest mara gizlock`

    // D8: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum GizlockSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D8: TAG_<NAME> = kTagBlock.first + n.
    enum GizlockTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kGizlock;
    }
}

#endif
