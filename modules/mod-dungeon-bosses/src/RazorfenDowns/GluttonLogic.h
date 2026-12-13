/*
 * mod-dungeon-bosses, Razorfen Downs D4: Glutton (8567), pure half (no engine headers;
 * tests/razorfen_downs_glutton_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D4 fills it. Build spec
 * docs/dungeons/razorfen-downs-rework.md (Glutton), handoff section 3.5 D4 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsGlutton (221820-221879), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/glutton.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsGlutton (1120-1139): the same numbers G1 registers for
 *             the same mechanics
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesGlutton 301982-301987 (the five corpses at kGluttonCorpses, the Bile stalker); the feast is
 *             RazorfenDownsKit::Feast (P6)
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is GluttonArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_GLUTTON_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_GLUTTON_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstdint>

namespace Glutton
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsGlutton;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsGlutton;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_GLUTTON;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_GLUTTON;
    inline constexpr char kKey[] = "glutton";               // the log key and `.dbtest rfd glutton`

    // D4: SPELL_<NAME> = kSpellSlice.first + n, each with a static_assert against kSpellSlice.last.
    enum GluttonSpells : std::uint32_t
    {
    };
    inline constexpr std::uint32_t kSpellsUsed = 0;

    // D4: TAG_<NAME> = kTagBlock.first + n.
    enum GluttonTags : std::uint32_t
    {
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kGlutton;
    }
}

#endif
