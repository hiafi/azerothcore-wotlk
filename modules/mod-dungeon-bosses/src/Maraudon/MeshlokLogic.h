/*
 * mod-dungeon-bosses, Maraudon D4: Meshlok the Harvester (12237), pure half (no engine headers;
 * tests/mara_meshlok_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D4 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Meshlok the Harvester), handoff section 3.5 D4 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsMeshlok (222510-222549), declared in apps/dbc-tools
 *             source/npcs/maraudon/meshlok.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsMeshlok (1260-1279): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesMeshlok 302054-302059
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is MeshlokArena(); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_MESHLOK_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_MESHLOK_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Meshlok
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsMeshlok;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsMeshlok;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesMeshlok;
    // No slot (the rare, section 7 #13 A): ShowBossInfo takes MaraudonRework::kBossCount.
    inline constexpr std::uint32_t kSlot = MaraudonRework::kBossCount;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_MESHLOK;
    inline constexpr char kKey[] = "meshlok";               // the log key and `.dbtest mara meshlok`

    // D4: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum MeshlokSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D4: TAG_<NAME> = kTagBlock.first + n.
    enum MeshlokTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kMeshlok;
    }
}

#endif
