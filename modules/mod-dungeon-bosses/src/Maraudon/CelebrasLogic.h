/*
 * mod-dungeon-bosses, Maraudon D5: Celebras the Cursed (12225), pure half (no engine headers;
 * tests/mara_celebras_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D5 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Celebras the Cursed), handoff section 3.5 D5 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsCelebras (222550-222619), declared in apps/dbc-tools
 *             source/npcs/maraudon/celebras_the_cursed.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsCelebras (1280-1299): the same
 *             numbers G1 registers for the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesCelebras 302060-302069
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_CELEBRAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_CELEBRAS_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace Celebras
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsCelebras;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsCelebras;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesCelebras;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_CELEBRAS;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_CELEBRAS;
    inline constexpr char kKey[] = "celebras";              // the log key and `.dbtest mara celebras`

    // D5: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum CelebrasSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D5: TAG_<NAME> = kTagBlock.first + n.
    enum CelebrasTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kCelebras;
    }
}

#endif
