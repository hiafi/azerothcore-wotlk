/*
 * mod-dungeon-bosses, Maraudon D6: Rotgrip (13596), pure half (no engine headers;
 * tests/mara_rotgrip_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D6 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Rotgrip), handoff section 3.5 D6 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsRotgrip (222620-222689), declared in apps/dbc-tools
 *             source/npcs/maraudon/rotgrip.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsRotgrip (1300-1319): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesRotgrip 302070-302075
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_ROTGRIP_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_ROTGRIP_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Rotgrip
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsRotgrip;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsRotgrip;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesRotgrip;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_ROTGRIP;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_ROTGRIP;
    inline constexpr char kKey[] = "rotgrip";               // the log key and `.dbtest mara rotgrip`

    // D6: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum RotgripSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D6: TAG_<NAME> = kTagBlock.first + n.
    enum RotgripTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kRotgrip;
    }
}

#endif
