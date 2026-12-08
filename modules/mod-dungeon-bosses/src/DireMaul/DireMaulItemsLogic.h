/*
 * mod-dungeon-bosses, Dire Maul: the list item effects of the Dire Maul gear stage (DMG-FX1). The ids mirror
 * apps/dbc-tools/source/items/dire_maul_effects.py and source/npcs/dire_maul/items.py (the `dire_maul_items`
 * reservation: spells 217040-217159, creatures 301355-301359; this file's slice: spells 217040-217069, creature
 * 301355). The engine glue is dire_maul_items.cpp. The dungeon build adds its own files to this folder later: every
 * name here carries the item (PIMGIB, MINDTAP, LAST_CALL), never a boss mechanic's name, and the namespace is
 * DireMaulItems. The set bonuses (DungeonSets/DireMaulSetLogic.h) and the hard mode items
 * (DireMaulHardModeItemsLogic.h) keep their own headers.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/dire_maul_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, potencies,
 * amounts, charges. Only the imp's target pick, its stay rule, its spot and timer, the mana power check and the Last
 * Call charge rule are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstdint>

namespace DireMaulItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `dire_maul_items` (the Dire Maul gear stage); the copies of the scaled effects mint from
    // the `item_spell_copy` block, never from here. The build's `dire_maul` reservation starts at spell 217160 and
    // creature 301620.
    IdSlice constexpr kSpellsDireMaulItems{ 217040, 217159 };
    IdSlice constexpr kSpellsListEffects{ 217040, 217069 };
    IdSlice constexpr kSpellsListDeclared{ 217040, 217052 };
    IdSlice constexpr kCreaturesDireMaulItems{ 301355, 301359 };

    enum DireMaulItemSpells : std::uint32_t
    {
        SPELL_PIMGIBS_COLLAR            = 217040,   // Pimgib's Collar, Equip: the proc aura
                                                    // (spell_dmaul_item_pimgibs_collar)
        SPELL_PIMGIBS_IMP               = 217041,   // the imp's 10 sec buff (spell_dmaul_item_pimgibs_imp)
        SPELL_PIMGIBS_FIREBOLT          = 217042,   // the bolt the wearer casts for the imp
        SPELL_MINDTAP_TALISMAN          = 217043,   // Mindtap Talisman, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_dmaul_item_mindtap_talisman)
        SPELL_MINDTAP                   = 217044,   // the mana restore (pure data)
        SPELL_VIGILANCE                 = 217045,   // Vigilance Charm, Use: Dodge rating (pure data)
        SPELL_KREEGS_BREW               = 217046,   // Kreeg's Mug, Use: the drink (pure data)
        SPELL_LAST_CALL                 = 217047,   // Last Call Bell, Use: the charged haste buff
                                                    // (spell_dmaul_item_last_call; one spell for every tier)
        SPELL_COUNTERATTACK_LODESTONE   = 217048,   // Counterattack Lodestone, Equip (pure data)
        SPELL_COUNTERATTACK             = 217049,   // the readied riposte (pure data)
        SPELL_COUNTERATTACK_STRIKE      = 217050,   // the strike (pure data)
        SPELL_RAZOR_GAUNTLETS           = 217051,   // Razor Gauntlets, Equip (pure data)
        SPELL_RAZOR_THORNS              = 217052,   // the thorns (pure data)
        // 217053-217069 spare (list effects)
    };

    enum DireMaulItemCreatures : std::uint32_t
    {
        NPC_PIMGIBS_IMP                 = 301355,   // Pimgib's Imp, look only (no script of its own)
    };

    // The declared spell `spellId` copies (itself when declared here), else 0. The copies come from the generated
    // table (lib/item_spell_copies.py).
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        if (kSpellsListDeclared.Contains(spellId))
            return spellId;
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return kSpellsListDeclared.Contains(copy.base) ? copy.base : 0;
        return 0;
    }

    // Every list effect spell, a base id or one of its tier copies (a Haunting Mark style skip asks it).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Stockade and Zul'Gurub items' CastStamp, copied). An area spell
    // reaches a proc check once per target it hits, all with the same Spell object; the object's address, id and cast
    // count group the hits, and `moment` (a delayed spell's launch moment, else the game time of the update the spell
    // hits in) pins the cast in time against address reuse. An event without a spell has a null `spell`: every one is
    // its own attempt. The scripts record the stamp in DoCheckProc, before the engine's chance roll.
    struct CastStamp
    {
        void const* spell = nullptr;
        std::uint32_t spellId = 0;
        std::uint8_t castCount = 0;
        std::uint64_t moment = 0;
    };

    constexpr std::uint64_t CastMoment(std::uint64_t delayStart, std::uint64_t nowMs)
    {
        return delayStart != 0 ? delayStart : nowMs;
    }

    constexpr bool SameCast(CastStamp const& last, CastStamp const& now)
    {
        return now.spell != nullptr && last.spell == now.spell && last.spellId == now.spellId
            && last.castCount == now.castCount && last.moment == now.moment;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The enemy a payout lands on: alive, attackable by the wearer, already in combat (a bonus never pulls), not
    // under a crowd control that damage breaks, and never a unit on a player's side (a player, a pet, a charmed unit):
    // the imp picks its own target, the Zul'Gurub "picks on its own" rule.
    struct PayoutTarget
    {
        bool exists = false;
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
        bool playerSide = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.exists && victim.alive && victim.attackable && victim.inCombat && !victim.breakableCrowdControl
            && !victim.playerSide;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pimgib's Collar

    // What a proc of the Collar counts: the wearer's own spell (an item's spell, a grenade, never), on an enemy that a
    // payout may reach. The data keeps landed harmful spells only; one roll per cast is checked apart.
    constexpr bool CollarCounts(bool actorIsWearer, bool wearerAlive, bool fromItem, PayoutTarget const& victim)
    {
        return actorIsWearer && wearerAlive && !fromItem && PayoutReaches(victim);
    }

    // One imp candidate for a bolt. `inRange`: within the Firebolt's range of the wearer.
    struct ImpCandidate
    {
        PayoutTarget state;
        bool inRange = false;
    };

    enum class ImpPick : std::uint8_t
    {
        None,
        Selected,   // the wearer's current target
        Fallback,   // the enemy the proc hit
    };

    // G6 A: the wearer's current target when it is a valid enemy in combat and in range, else the proc's enemy (the
    // same rule), else no bolt this tick.
    constexpr ImpPick PickImpTarget(ImpCandidate const& selected, ImpCandidate const& fallback)
    {
        if (PayoutReaches(selected.state) && selected.inRange)
            return ImpPick::Selected;
        if (PayoutReaches(fallback.state) && fallback.inRange)
            return ImpPick::Fallback;
        return ImpPick::None;
    }

    // The imp stays while the wearer lives and fights; otherwise the buff (and the imp with it) ends.
    constexpr bool ImpStays(bool wearerAlive, bool wearerInCombat)
    {
        return wearerAlive && wearerInCombat;
    }

    // The imp's own despawn timer: the buff's remaining time plus a short tail (the buff's end sends it away first;
    // the timer only catches a wearer that left the map with the buff on). Re-armed on every refresh.
    std::uint32_t constexpr kImpTailMs = 1000;

    constexpr std::uint32_t ImpStayMs(std::int32_t buffRemainingMs)
    {
        return (buffRemainingMs > 0 ? std::uint32_t(buffRemainingMs) : 0u) + kImpTailMs;
    }

    // Where the imp stands and follows: beside the wearer, on its left, this far out (radians from the facing).
    float constexpr kImpFollowDistance = 2.0f;
    float constexpr kImpFollowAngle = 1.5707964f;
    // The Firebolt's range (the spell's 40 yd); a target farther than this is skipped, never cast at.
    float constexpr kFireboltRange = 40.0f;

    // ----------------------------------------------------------------------------------------------------------------
    // Mindtap Talisman

    std::uint32_t constexpr kPowerMana = 0;    // POWERS POWER_MANA (SharedDefines.h)

    // A spell that costs mana (REQ_MANA_COST in spell_proc reads ManaCost, which is the cost in any power): its power
    // type is mana and it has a flat or percent cost; an item's spell never counts.
    constexpr bool CostsMana(std::uint32_t powerType, std::uint32_t manaCost, std::uint32_t manaCostPct, bool fromItem)
    {
        return !fromItem && powerType == kPowerMana && (manaCost != 0 || manaCostPct != 0);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Last Call Bell

    // What the charge check reads of a finished cast.
    struct LastCallCast
    {
        bool heals = false;         // a direct heal or a periodic heal aura among its effects
        std::int32_t castTimeMs = 0;  // the cast's own cast time (after haste and "instant" procs)
        bool channeled = false;
        bool fromItem = false;
        bool triggered = false;
    };

    // G2 A: a heal whose cast had a cast time spends a charge when it finishes; an instant, channeled, triggered or
    // item heal spends none (damage casts are hasted while it lasts but spend nothing).
    constexpr bool SpendsLastCallCharge(LastCallCast const& cast)
    {
        return cast.heals && cast.castTimeMs > 0 && !cast.channeled && !cast.fromItem && !cast.triggered;
    }
}

#endif
