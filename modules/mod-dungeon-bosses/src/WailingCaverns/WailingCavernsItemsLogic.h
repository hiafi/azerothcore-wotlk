/*
 * mod-dungeon-bosses, Wailing Caverns: the list item effects of the Wailing Caverns gear stage (WCG-FX). The ids
 * mirror apps/dbc-tools/source/items/wailing_caverns_effects.py and source/npcs/wailing_caverns/items.py (the
 * `wailing_caverns_items` reservation: spells 218560-218659, creatures 301360-301364; this file's slice: spells
 * 218560-218589, creature 301360). The engine glue is wailing_caverns_items.cpp. The dungeon build adds its own files
 * to this folder: every name here carries the item (LIGHTNING_ROD, STINGING_VIPER, RIPCLAWS_COLLAR, ...), never a boss
 * mechanic's name, and the namespace is WailingCavernsItems. The set bonuses (DungeonSets/WailingCavernsSetLogic.h)
 * and the hard mode items (WailingCavernsHardModeItemsLogic.h) keep their own headers.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/wailing_caverns_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, potencies,
 * amounts. Only the per-cast guard, the payout rule, the damage and heal checks, the Collar's refusal and Ripclaw's
 * spot and timing are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstdint>

namespace WailingCavernsItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `wailing_caverns_items` (the Wailing Caverns gear stage); the copies of the scaled effects
    // mint from the `item_spell_copy` block, never from here. The build's `wailing_caverns` reservation starts at spell
    // 219400 and creature 301750.
    IdSlice constexpr kSpellsWailingCavernsItems{ 218560, 218659 };
    IdSlice constexpr kSpellsListEffects{ 218560, 218589 };
    IdSlice constexpr kSpellsListDeclared{ 218560, 218570 };
    IdSlice constexpr kCreaturesWailingCavernsItems{ 301360, 301364 };

    enum WailingCavernsItemSpells : std::uint32_t
    {
        SPELL_PYTHASS_LIGHTNING_ROD     = 218560,   // Pythas's Lightning Rod, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_wc_item_pythass_lightning_rod)
        SPELL_CALLED_LIGHTNING          = 218561,   // the strike (pure data)
        SPELL_STINGING_VIPER            = 218562,   // Stinging Viper, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_wc_item_stinging_viper)
        SPELL_STINGING_VENOM            = 218563,   // the poison (pure data)
        SPELL_THUNDEROUS_BELLOW         = 218564,   // Thunder Lizard's Horn, Use: Haste rating (pure data)
        SPELL_CALL_RIPCLAW              = 218565,   // Ripclaw's Collar, Use (spell_wc_item_ripclaws_collar)
        SPELL_RIPCLAWS_POUNCE           = 218566,   // the pounce the wearer casts when Ripclaw lands
        SPELL_VENOMSTRIKE               = 218567,   // Venomstrike, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_wc_item_venomstrike)
        SPELL_VENOM_SHOT                = 218568,   // the strike (pure data)
        SPELL_NARALEXS_DREAMCATCHER     = 218569,   // Naralex's Dreamcatcher, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_wc_item_naralexs_dreamcatcher)
        SPELL_PLEASANT_DREAM            = 218570,   // the heal over time (pure data)
        // 218571-218589 spare (list effects)
    };

    enum WailingCavernsItemCreatures : std::uint32_t
    {
        NPC_RIPCLAW                     = 301360,   // Ripclaw, look only (no script of its own)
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
    // One roll per cast (Systems.md section 5; the Stockade and Dire Maul items' CastStamp, copied). An area spell
    // reaches a proc check once per target it hits, all with the same Spell object; the object's address, id and cast
    // count group the hits, and `moment` (a delayed spell's launch moment, else the game time of the update the spell
    // hits in) pins the cast in time against address reuse. An event without a spell (an auto attack) has a null
    // `spell`: every one is its own attempt. The scripts record the stamp in DoCheckProc, before the engine's roll,
    // for the first target that passes the effect's own rule.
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
    // under a crowd control that damage breaks, and never a unit on a player's side (a player, a pet, a charmed unit).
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

    // What the damage and heal checks read of the cast spell's effects.
    struct CastEffects
    {
        bool directDamage = false;      // SCHOOL_DAMAGE or HEALTH_LEECH
        bool periodicDamage = false;    // a PERIODIC_DAMAGE, PERIODIC_LEECH, PERIODIC_DAMAGE_PERCENT or
                                        // PERIODIC_TRIGGER_SPELL aura (a damage over time or a channel's pulses)
        bool directHeal = false;        // HEAL or HEAL_PCT
        bool periodicHeal = false;      // a PERIODIC_HEAL aura
    };

    // A cast that deals damage: a direct hit or a damage over time's application (whose hit event carries no damage).
    constexpr bool IsDamagingCast(CastEffects const& effects)
    {
        return effects.directDamage || effects.periodicDamage;
    }

    // A cast that heals: a direct heal or a heal over time's application (a buff or a shield is not a heal).
    constexpr bool IsHealCast(CastEffects const& effects)
    {
        return effects.directHeal || effects.periodicHeal;
    }

    // Who cast what: the wearer's own spell (not another unit's, never an item's: a grenade, a Use), the wearer alive.
    struct ProcCast
    {
        bool actorIsWearer = false;
        bool wearerAlive = false;
        bool fromItem = false;
    };

    constexpr bool WearersOwnCast(ProcCast const& cast)
    {
        return cast.actorIsWearer && cast.wearerAlive && !cast.fromItem;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pythas's Lightning Rod: the wearer's own damaging spell on an enemy a payout may reach.
    constexpr bool LightningRodCounts(ProcCast const& cast, CastEffects const& effects, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && IsDamagingCast(effects) && PayoutReaches(victim);
    }

    // Stinging Viper and Venomstrike: a landed weapon hit or ability of the wearer's (an auto attack has no spell, so
    // `fromItem` stays false) on an enemy a payout may reach. The data keeps landed melee (Viper) or ranged
    // (Venomstrike) hits with damage.
    constexpr bool WeaponProcCounts(ProcCast const& cast, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && PayoutReaches(victim);
    }

    // Naralex's Dreamcatcher: the wearer's own heal (G7 A), on whatever unit it landed on (the wearer included) while
    // that unit lives. No friendliness check: a heal lands only on a unit it may heal.
    constexpr bool DreamcatcherCounts(ProcCast const& cast, CastEffects const& effects, bool targetAlive)
    {
        return WearersOwnCast(cast) && IsHealCast(effects) && targetAlive;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Ripclaw's Collar

    // G6 A: the Use needs the wearer's hostile target in combat (the spell's own range, 30 yd, checks the distance);
    // a target a payout may not reach refuses the Use (the cooldown is not spent).
    constexpr bool CollarAccepts(PayoutTarget const& target)
    {
        return PayoutReaches(target);
    }

    // Where Ripclaw appears: beside the wearer, on its right, this far out (radians from the facing, a
    // collision-checked spot).
    float constexpr kRipclawSpawnDistance = 2.0f;
    float constexpr kRipclawSpawnAngle = -1.5707964f;
    // The leap: horizontal and vertical speed (yd a sec) of Ripclaw's MoveJump.
    float constexpr kRipclawLeapSpeedXY = 30.0f;
    float constexpr kRipclawLeapSpeedZ = 8.0f;
    // The strike lands on landing, or after this long, whichever is first; never sooner than the next update.
    std::uint32_t constexpr kRipclawStrikeMaxMs = 1000;
    std::uint32_t constexpr kRipclawStrikeMinMs = 100;
    // Ripclaw leaves this long after the strike.
    std::uint32_t constexpr kRipclawLingerMs = 2000;

    // The leap's flight time over `distance` yd (MoveJump keeps a constant horizontal speed).
    constexpr std::uint32_t RipclawLeapMs(float distance)
    {
        return distance > 0.0f ? std::uint32_t(distance / kRipclawLeapSpeedXY * 1000.0f) : 0u;
    }

    // When the strike lands after the Use's hit: on landing, at most 1 sec, at least the next update.
    constexpr std::uint32_t RipclawStrikeMs(std::uint32_t leapMs)
    {
        return leapMs > kRipclawStrikeMaxMs ? kRipclawStrikeMaxMs
            : (leapMs < kRipclawStrikeMinMs ? kRipclawStrikeMinMs : leapMs);
    }

    // Ripclaw's own despawn timer: the strike's moment plus the linger.
    constexpr std::uint32_t RipclawStayMs(std::uint32_t strikeMs)
    {
        return strikeMs + kRipclawLingerMs;
    }

    // At the strike's moment: the wearer lives, the target is still one a payout may reach, and it can be seen from
    // where Ripclaw landed (from the wearer when no Ripclaw came).
    constexpr bool RipclawStrikes(bool wearerAlive, PayoutTarget const& victim, bool inSight)
    {
        return wearerAlive && PayoutReaches(victim) && inSight;
    }
}

#endif
