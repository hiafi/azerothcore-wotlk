/*
 * mod-dungeon-bosses, Maraudon D9: Princess Theradras (12201), pure half (no engine headers;
 * tests/mara_theradras_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D9 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Princess Theradras), handoff section 3.5 D9 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsTheradras (222830-222909), declared in apps/dbc-tools
 *             source/npcs/maraudon/princess_theradras.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsTheradras (1360-1379): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesTheradras 302092-302099
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_THERADRAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_THERADRAS_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Theradras
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsTheradras;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsTheradras;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesTheradras;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_THERADRAS;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_THERADRAS;
    inline constexpr char kKey[] = "theradras";             // the log key and `.dbtest mara theradras`

    // D9: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum TheradrasSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D9: TAG_<NAME> = kTagBlock.first + n.
    enum TheradrasTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kTheradras;
    }
}

#endif
