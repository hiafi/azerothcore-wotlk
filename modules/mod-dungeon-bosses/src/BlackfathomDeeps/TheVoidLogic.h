/*
 * mod-dungeon-bosses, Blackfathom Deeps D8H: the hard mode The Void (Aku'mai, heroic only, human only) and the Twilight
 * Reliquary 301580, pure half (no engine headers; tests/blackfathom_deeps_the_void_test.cpp). The stub WP-S0
 * pre-wired (handoff section 3.2); D8H fills it. Build spec docs/dungeons/blackfathom-deeps-rework.md (The Void,
 * S:1276-1308, 1370-1374, 1376-1425), handoff section 3.5 D8H digest, 3.6 (600,000), 3.7, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsVoid (221480-221539), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/akumai_hard_mode.py
 *   Tags      inside 1040-1049 (the hard mode's half of Aku'mai's block 1030-1049; D8 keeps 1030-1039)
 *   Tune      every percent and cadence (rule 24); the hard mode at least heroic on every value
 *
 * The arming rules (ReliquaryOpen, VoidArmAllowed, VoidPull, VoidLootLit) are the instance's, in
 * BlackfathomDeepsRework.h; this header consumes them. Engine hooks: AkumaiFight.h.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_THE_VOID_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_THE_VOID_LOGIC_H

#include "AkumaiLogic.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <cstdint>

namespace TheVoid
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsVoid;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 1040, 1049 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_AKUMAI;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_AKUMAI;
    inline constexpr std::uint32_t kReliquaryEntry = BlackfathomDeepsRework::GO_TWILIGHT_RELIQUARY;
    inline constexpr char kKey[] = "void";                  // the log key and `.dbtest bfd void`
    inline constexpr char kReliquaryKey[] = "reliquary";    // `.dbtest bfd reliquary`

    // D8H: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum TheVoidSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D8H: TAG_<NAME> = kTagBlock.first + n.
    enum TheVoidTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7
        inline constexpr std::uint32_t kHealth = BlackfathomDeepsRework::Health::kTheVoid;     // section 3.6
    }
}

#endif
