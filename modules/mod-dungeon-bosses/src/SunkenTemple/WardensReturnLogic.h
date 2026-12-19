/*
 * mod-dungeon-bosses, Sunken Temple D7H: The Wardens Return (Atal'alarion's hard mode), pure half (no engine headers;
 * tests/sunk_wardens_return_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D7H fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D7H digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsAtalHardMode (224370-224449), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/atalalarion_hard_mode.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsAtalHardMode (1560-1569)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesAtalHardMode 302195-302209
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WARDENS_RETURN_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WARDENS_RETURN_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace WardensReturn
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsAtalHardMode;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsAtalHardMode;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesAtalHardMode;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_ATALALARION;
    inline constexpr std::uint32_t kKillSlot = SunkenTempleRework::SLOT_HM_ATALALARION;   // the instance writes it
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_ATALALARION;
    inline constexpr char kKey[] = "atalhm";                // the log key and `.dbtest sunk atalhm`

    // D7H: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum WardensReturnSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D7H: TAG_<NAME> = kTagBlock.first + n.
    enum WardensReturnTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr std::uint32_t kHealth = SunkenTempleRework::Health::kAtalHardMode;
        inline constexpr std::uint32_t kPitDefenderHealth = SunkenTempleRework::Health::kPitDefender;
    }
}

#endif
