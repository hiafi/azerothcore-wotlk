/*
 * mod-dungeon-bosses, dungeon sets: Embrace of the Viper, stock ItemSet 162 restated for the Wailing Caverns gear
 * (docs/dungeons/wailing-caverns-rework.md ## Loot, "The set", ruling 65; QUESTIONS G2 B as amended by the user
 * 2026-12-08). The ids mirror apps/dbc-tools/source/items/wailing_caverns_sets.py (the `wailing_caverns_items`
 * reservation's SETS slice 218590-218604). The engine glue is wailing_caverns_set_bonuses.cpp.
 *
 * Pure: no engine headers, so the host test (tests/wailing_caverns_set_bonuses_test.cpp) includes it.
 *
 * Every number a tooltip reads stays in the spell data (the chance, the internal cooldown, the Bite's potency and
 * duration, the haste percent). What lives here: the ids, the proc flags the 3 piece listens to and the 5 piece's lack
 * of any (lib/test_wailing_caverns_sets.py checks both against the spell_proc data), the aura handle modes that grant
 * the 5 piece haste (the Bite's application or reapplication, never a tick), and the haste duration rule.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_SET_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_SET_LOGIC_H

#include "DireMaulSetLogic.h"
#include <cstdint>

namespace WailingCavernsSet
{
    // The Dire Maul jewelry sets' pure helpers, shared rather than copied: the id slice type, the engine's Proc Chance
    // scaling of a set bonus chance and the once-per-cast guard.
    using DireMaulSet::CastEvent;
    using DireMaulSet::CastGuard;
    using DireMaulSet::IdSlice;
    using DireMaulSet::ProcChancePct;

    // ids.yaml reservation `wailing_caverns_items`, the SETS slice (218594-218604 spare).
    IdSlice constexpr kSpellsWailingCavernsSet{ 218590, 218604 };

    enum WailingCavernsSetSpells : std::uint32_t
    {
        SPELL_VIPERS_BITE                   = 218590,   // 3 piece (spell_wc_set_vipers_bite)
        SPELL_VIPERS_BITE_DOT               = 218591,   // the poison (spell_wc_set_vipers_bite_dot)
        SPELL_EMBRACE_OF_THE_VIPER          = 218592,   // 5 piece marker, no proc
        SPELL_EMBRACE_OF_THE_VIPER_HASTE    = 218593,   // the haste buff, in no spell group
    };

    // spell_proc ProcFlags (SpellMgr.h ProcFlags; wailing_caverns_set_bonuses.cpp checks the engine values).
    std::uint32_t constexpr kProcDoneMeleeAutoAttack = 0x00000004;
    std::uint32_t constexpr kProcDoneSpellMeleeDmgClass = 0x00000010;
    std::uint32_t constexpr kProcDoneRangedAutoAttack = 0x00000040;
    std::uint32_t constexpr kProcDoneSpellRangedDmgClass = 0x00000100;
    std::uint32_t constexpr kProcDonePeriodic = 0x00040000;

    // Viper's Bite listens to landed melee and ranged hits (auto attacks and abilities), never to periodic ticks.
    std::uint32_t constexpr kVipersBiteProcFlags = kProcDoneMeleeAutoAttack | kProcDoneSpellMeleeDmgClass |
        kProcDoneRangedAutoAttack | kProcDoneSpellRangedDmgClass;
    // Embrace of the Viper is no proc: nothing an event does, a tick included, reaches it.
    std::uint32_t constexpr kEmbraceProcFlags = 0;

    // AuraEffectHandleModes (SpellAuraDefines.h; the .cpp checks the engine values). Plain integers, not an enum, so
    // comparing them with the engine's enum is no deprecated enum-enum comparison.
    std::uint8_t constexpr kHandleReal = 0x01;            // the aura's first application (or its removal)
    std::uint8_t constexpr kHandleSendForClient = 0x02;
    std::uint8_t constexpr kHandleChangeAmount = 0x04;    // a recalculated amount
    std::uint8_t constexpr kHandleReapply = 0x08;         // the same caster's new Bite refreshing the old one
    std::uint8_t constexpr kHandleStat = 0x10;
    std::uint8_t constexpr kHandleSkill = 0x20;

    // The modes the Bite's apply hook is registered for: the Bite applied or reapplied to a target (user ruling
    // 2026-12-08). A periodic tick calls no apply handler at all, and an amount change alone is no application.
    std::uint8_t constexpr kEmbraceHandleMask = kHandleReal | kHandleReapply;

    constexpr bool GrantsEmbrace(std::uint8_t mode)
    {
        return (mode & kEmbraceHandleMask) != 0;
    }

    // The haste buff's duration after a Bite lands: the Bite's full (maximum) duration, never shortening what is left
    // of a buff an earlier Bite gave. 0: no buff (a Bite with no positive duration grants nothing).
    constexpr std::int32_t EmbraceDurationMs(std::int32_t biteMaxDurationMs, std::int32_t buffRemainingMs)
    {
        if (biteMaxDurationMs <= 0)
            return 0;
        return buffRemainingMs > biteMaxDurationMs ? buffRemainingMs : biteMaxDurationMs;
    }
}

#endif
