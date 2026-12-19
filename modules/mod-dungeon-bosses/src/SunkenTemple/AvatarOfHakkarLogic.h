/*
 * mod-dungeon-bosses, Sunken Temple D5: the Avatar of Hakkar (8443), pure half (no engine headers;
 * tests/sunk_avatar_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D5 fills it. Build spec
 * docs/dungeons/sunken-temple-rework.md, handoff section 3.5 D5 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsAvatar (223960-224059), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/avatar_of_hakkar.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsAvatar (1490-1509)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesAvatar 302150-302159
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_AVATAR_OF_HAKKAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_AVATAR_OF_HAKKAR_LOGIC_H

#include "SunkenTempleRework.h"
#include <cstdint>

namespace AvatarOfHakkar
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsAvatar;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsAvatar;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesAvatar;
    inline constexpr SunkenTempleRework::IdSlice kGameObjectSlice = SunkenTempleRework::kGameObjectsAvatar;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_AVATAR;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_AVATAR_OF_HAKKAR;
    inline constexpr char kKey[] = "avatar";                // the log key and `.dbtest sunk avatar`

    // D5: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum AvatarOfHakkarSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D5: TAG_<NAME> = kTagBlock.first + n.
    enum AvatarOfHakkarTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kAvatar;
    }
}

#endif
