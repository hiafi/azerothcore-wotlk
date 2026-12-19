/*
 * mod-dungeon-bosses, Sunken Temple D6H: Wake the Dreamer (the Shade's hard mode), pure half (no engine headers;
 * tests/sunk_wake_the_dreamer_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D6H fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D6H digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsShadeHardMode (224160-224239), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/shade_hard_mode.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsShadeHardMode (1530-1539)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesShadeHardMode 302175-302189
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WAKE_THE_DREAMER_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WAKE_THE_DREAMER_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace WakeTheDreamer
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsShadeHardMode;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsShadeHardMode;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesShadeHardMode;
    inline constexpr SunkenTempleRework::IdSlice kGameObjectSlice = SunkenTempleRework::kGameObjectsShadeHardMode;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_SHADE;
    inline constexpr std::uint32_t kKillSlot = SunkenTempleRework::SLOT_HM_SHADE;     // the instance writes it
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_SHADE_OF_ERANIKUS;
    inline constexpr std::uint32_t kFontEntry = SunkenTempleRework::GO_ESSENCE_FONT;
    inline constexpr char kKey[] = "shadehm";               // the log key and `.dbtest sunk shadehm`

    // D6H: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum WakeTheDreamerSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D6H: TAG_<NAME> = kTagBlock.first + n.
    enum WakeTheDreamerTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr std::uint32_t kHealth = SunkenTempleRework::Health::kShadeHardMode;
    }
}

#endif
