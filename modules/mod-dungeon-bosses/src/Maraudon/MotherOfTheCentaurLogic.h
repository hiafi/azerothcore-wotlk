/*
 * mod-dungeon-bosses, Maraudon D9H: the hard mode Mother of the Centaur (Princess Theradras, heroic only, human only)
 * and Zaetar's Bound Spirit 302107, pure half (no engine headers; tests/mara_mother_of_the_centaur_test.cpp). The stub
 * WP-S0 pre-wired (handoff section 3.2); D9H fills it. Build spec docs/dungeons/maraudon-rework.md (Mother of the
 * Centaur), handoff section 3.5 D9H digest, 3.6, 3.7, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsMother (222910-223009), declared in apps/dbc-tools
 *             source/npcs/maraudon/theradras_hard_mode.py
 *   Tags      the GM drill's tags, inside kDrillTagsMother (1380-1399; bots never fight the hard mode)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesMother 302100-302111: the five fight Khans 302100-302104, the War Standard 302105, Zaetar
 *             Freed 302106, Zaetar's Bound Spirit 302107 (npc_zaetar_bound_spirit), the inside ghosts of Gelk, Kolk
 *             and Magra 302108-302110 (copies of 12239-12241 at kGelkGhostSpot, kKolkGhostSpot, kMagraGhostSpot).
 *             The arming rules (HardModeArmCheck, HardModeOpen, HardModePull, HardModeLootLit, PickAmuletHolder) are
 *             the instance's, in MaraudonRework.h; this header consumes them. Engine hooks: TheradrasFight.h
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is TheradrasArena(); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_MOTHER_OF_THE_CENTAUR_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_MOTHER_OF_THE_CENTAUR_LOGIC_H

#include "MaraudonRework.h"
#include <cstdint>

namespace MotherOfTheCentaur
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsMother;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsMother;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesMother;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_THERADRAS;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_THERADRAS;
    inline constexpr char kKey[] = "mother";                // the log key and `.dbtest mara mother`
    inline constexpr std::uint32_t kBoundSpiritEntry = MaraudonRework::NPC_ZAETAR_BOUND_SPIRIT;
    inline constexpr char kBoundSpiritKey[] = "bound";      // `.dbtest mara bound`

    // D9H: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum MotherOfTheCentaurSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D9H: TAG_<NAME> = kTagBlock.first + n.
    enum MotherOfTheCentaurTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr std::uint32_t kHealth = MaraudonRework::Health::kMother;        // section 3.6
        inline constexpr std::uint32_t kFightKhanHealth = MaraudonRework::Health::kFightKhan;
        inline constexpr std::uint32_t kWarStandardHealth = MaraudonRework::Health::kWarStandard;
    }
}

#endif
