/*
 * mod-dungeon-bosses: the caster and melee trinket effects (dps trinket effects stage 1, 2026-12-10; user pick A for
 * all thirteen). The ids mirror the dungeons' effects files in apps/dbc-tools/source/items/ (gnomeregan_effects.py,
 * ragefire_chasm_effects.py, scarlet_monastery_effects.py, zul_farrak_effects.py, uldaman_effects.py,
 * blackrock_spire_effects.py, stratholme_effects.py; dps_trinket_kit.py has the shared rules) and
 * source/npcs/stratholme/items.py (the Crimson Cannon look, creature 300470). The engine glue is dps_trinkets.cpp; each
 * script name keeps its dungeon's prefix (spell_gnomer_item_, spell_rfc_item_, spell_sm_item_, spell_zf_item_,
 * spell_uldaman_item_, spell_brs_item_, spell_strat_item_).
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/dps_trinkets_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, potencies,
 * the Backup Drive's share and the Burning Page's line count (effect amounts), the stack caps. Only the per-cast guard,
 * the payout rule, the record, the soul and the cannon's checks are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_DPS_TRINKETS_LOGIC_H
#define MOD_DUNGEON_BOSSES_DPS_TRINKETS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstdint>

namespace DpsTrinkets
{
    enum DpsTrinketSpells : std::uint32_t
    {
        // Gnomeregan (`gnomeregan_items` 214240-214279)
        SPELL_BACKUP_DRIVE          = 214251,   // Use: DUMMY share, records (spell_gnomer_item_backup_drive)
        SPELL_BACKUP_REPLAY         = 214252,   // the replay, sized by the script (one spell for every tier)
        SPELL_6000_VOLT_CAPACITOR   = 214253,   // Equip: PROC_TRIGGER_SPELL (spell_gnomer_item_6000_volt_capacitor)
        SPELL_VOLT_DISCHARGE        = 214254,   // the chain lightning (spell_gnomer_item_volt_discharge)
        // Ragefire Chasm (`ragefire_chasm_items` 213500-213539)
        SPELL_SEARING_BLADE_TALISMAN = 213510,  // Equip: PROC_TRIGGER_SPELL (spell_rfc_item_searing_blade_talisman)
        SPELL_SEARING_BLADE         = 213511,   // the sear (pure data)
        SPELL_EYE_OF_THE_EARTHBORER = 213512,   // Equip: PROC_TRIGGER_SPELL (spell_rfc_item_eye_of_the_earthborer)
        SPELL_EARTHBORER_ERUPTION   = 213513,   // the eruption (pure data)
        // Scarlet Monastery (`scarlet_monastery_items` 212000-212099)
        SPELL_BURNING_PAGE          = 212028,   // Equip: DUMMY line count (spell_sm_item_burning_page)
        SPELL_WRITTEN_LINE          = 212029,   // the lines (one spell for every tier)
        SPELL_PAGE_FIRE             = 212030,   // the firebolt (scaled per tier: cast the tier's copy)
        SPELL_MEDAL_OF_THE_PROVING_GROUND = 212031, // Use: PROC_TRIGGER_SPELL
                                                // (spell_sm_item_medal_of_the_proving_ground)
        SPELL_PROVEN                = 212032,   // the Strength (scaled per tier)
        // Zul'Farrak (`zul_farrak_items` 213800-213839)
        SPELL_VESSEL_OF_LOST_SOULS  = 213810,   // Equip: marks (data), a kill takes the soul (script)
        SPELL_SOULMARK              = 213811,   // the mark (spell_zf_item_vessel_soulmark)
        SPELL_LOST_SOUL             = 213812,   // the souls held (one spell for every tier)
        SPELL_RELEASE_SOULS         = 213813,   // Use (spell_zf_item_vessel_of_lost_souls)
        SPELL_SOUL_BOLT             = 213814,   // one released soul (scaled per tier)
        SPELL_ILL_GOTTEN_COIN       = 213815,   // Use: heads (spell_zf_item_ill_gotten_coin)
        SPELL_TAILS                 = 213816,   // tails (scaled per tier)
        // Uldaman (`uldaman_items` 214680-214719)
        SPELL_DIRECTIVE_CORE        = 214687,   // Use: PROC_TRIGGER_SPELL (spell_uldaman_item_directive_core)
        SPELL_ERADICATE             = 214688,   // the strike (pure data)
        // Blackrock Spire (`blackrock_spire_items` 206800-206829)
        SPELL_HEART_OF_WYRMTHALAK   = 206814,   // Equip: PROC_TRIGGER_SPELL (spell_brs_item_heart_of_wyrmthalak)
        SPELL_FLAME_LASH            = 206815,   // the lash (pure data)
        SPELL_SMOLDERWEBS_EYE       = 206816,   // Use: the poison (spell_brs_item_smolderwebs_eye)
        // Stratholme (`stratholme_items` 205660-205699)
        SPELL_RAMSTEINS_LIGHTNING_BOLTS = 205673, // Use: one pulse (pure data)
        SPELL_RAMSTEINS_PULSE       = 205674,   // the area strike (spell_strat_item_ramsteins_lightning_bolts)
        SPELL_CANNONBALL_RUNNER     = 205675,   // Use: PERIODIC_DUMMY (spell_strat_item_cannonball_runner)
        SPELL_CANNON_FIRE           = 205676,   // the shot's look, from the cannon (one spell for every tier)
        SPELL_CANNONBALL            = 205677,   // the shot's damage, from the wearer (scaled per tier)
    };

    enum DpsTrinketCreatures : std::uint32_t
    {
        NPC_CRIMSON_CANNON          = 300470,   // Cannonball Runner's cannon, look only (no script of its own)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Wailing Caverns items' CastStamp, copied). An area spell reaches a
    // proc check once per target it hits, all with the same Spell object; the object's address, id and cast count
    // group the hits, and `moment` (a delayed spell's launch moment, else the game time of the update the spell hits
    // in) pins the cast in time against address reuse. An event without a spell (an auto attack) has a null `spell`:
    // every one is its own attempt.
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
    // The enemy a payout lands on (the Wailing Caverns payout rule): alive, attackable by the wearer, already in combat
    // (a bonus never pulls), not under a crowd control that damage breaks, and never a unit on a player's side (a
    // player, a pet, a charmed unit).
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

    // What the damage checks read of the cast spell's effects.
    struct CastEffects
    {
        bool directDamage = false;      // SCHOOL_DAMAGE or HEALTH_LEECH
        bool periodicDamage = false;    // a PERIODIC_DAMAGE, PERIODIC_LEECH, PERIODIC_DAMAGE_PERCENT or
                                        // PERIODIC_TRIGGER_SPELL aura (a damage over time or a channel's pulses)
    };

    // A cast that deals damage: a direct hit or a damage over time's application (whose hit event carries no damage).
    constexpr bool IsDamagingCast(CastEffects const& effects)
    {
        return effects.directDamage || effects.periodicDamage;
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

    // Searing Blade Talisman and Burning Page: the wearer's own damaging spell on an enemy a payout may reach.
    constexpr bool SpellProcCounts(ProcCast const& cast, CastEffects const& effects, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && IsDamagingCast(effects) && PayoutReaches(victim);
    }

    // 6000 Volt Capacitor, Eye of the Earthborer, Directive Core and Heart of Wyrmthalak: a landed weapon hit or
    // ability of the wearer's (an auto attack has no spell, so `fromItem` stays false) on an enemy a payout may reach.
    constexpr bool WeaponProcCounts(ProcCast const& cast, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && PayoutReaches(victim);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Backup Drive

    // What a recorded hit is: damage of the wearer's own (not an item's) magic or none class spell or tick, on the
    // replay target locked when the backup started (user ruling M1 = A: damage to any other unit never counts), which
    // is not the wearer and not on a player's side. A melee or ranged class spell's tick (Rend, Serpent Sting is
    // magic) is not a spell's damage. Every item payout carries SUPPRESS_CASTER_PROCS, but the engine honors it for
    // direct hits only: a payout's damage over time ticks (the Searing Blade, Smolderweb's Eye) still raise
    // DONE_PERIODIC with no cast item, so the record rejects the attribute itself (review L1). No class spell has it.
    struct BackupHit
    {
        bool actorIsWearer = false;
        bool fromItem = false;
        bool suppressCasterProcs = false;   // an item payout, its ticks included
        bool magicOrNoneClass = false;
        bool isReplay = false;          // the drive's own replay (it carries SUPPRESS_CASTER_PROCS too)
        bool victimIsWearer = false;
        bool victimPlayerSide = false;
        bool victimIsReplayTarget = false;  // the target locked when the backup started
        std::uint32_t damage = 0;
    };

    constexpr bool BackupRecords(BackupHit const& hit)
    {
        return hit.actorIsWearer && !hit.fromItem && !hit.suppressCasterProcs && hit.magicOrNoneClass && !hit.isReplay
            && hit.victimIsReplayTarget && !hit.victimIsWearer && !hit.victimPlayerSide && hit.damage > 0;
    }

    // The replay: `pct` percent (the Use's effect 1 amount, the tier's) of what was recorded, capped at the largest
    // custom base points a spell takes.
    constexpr std::int32_t BackupReplayAmount(std::uint64_t recorded, std::int32_t pct)
    {
        if (pct <= 0 || recorded == 0)
            return 0;

        std::uint64_t const amount = recorded * std::uint64_t(pct) / 100u;
        return amount > std::uint64_t(INT32_MAX) ? INT32_MAX : std::int32_t(amount);
    }

    // The replay lands when the 10 sec ran out (not when the aura was cancelled, dispelled or the wearer died) and
    // something was recorded.
    constexpr bool BackupReplays(bool expired, bool wearerAlive, std::int32_t amount)
    {
        return expired && wearerAlive && amount > 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Burning Page

    // The line this cast writes reaches the threshold (the Equip's effect 1 amount): the page burns.
    constexpr bool PageBurns(std::uint32_t linesBefore, std::int32_t threshold)
    {
        return threshold > 0 && linesBefore + 1 >= std::uint32_t(threshold);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Vessel of Lost Souls

    // A death worth a soul: a player that yields honor, or a creature that is not a critter, not a totem and not a
    // player's (a grey creature counts: the vessel is not an experience trinket).
    struct SoulVictim
    {
        bool isPlayer = false;
        bool honorTarget = false;
        bool isCreature = false;
        bool critter = false;
        bool totem = false;
        bool playerControlled = false;
    };

    constexpr bool WorthASoul(SoulVictim const& victim)
    {
        if (victim.isPlayer)
            return victim.honorTarget;

        return victim.isCreature && !victim.critter && !victim.totem && !victim.playerControlled;
    }

    // The mark ended by the death of a victim worth a soul, and the wearer lives and still wears the vessel.
    constexpr bool SoulTaken(bool byDeath, bool wearerAlive, bool wearsVessel, SoulVictim const& victim)
    {
        return byDeath && wearerAlive && wearsVessel && WorthASoul(victim);
    }

    // A kill proc of the Equip (the killing blow, a pet's or totem's kill, a KillCredit assist): a killing hit marks
    // nothing (the procs run after the damage, so the mark is cast at a dead enemy), so the kill takes the soul itself,
    // unless the enemy still carries the wearer's Soulmark (that one gives its soul at the death; never two).
    constexpr bool KillTakesSoul(bool markedByWearer, bool wearerAlive, SoulVictim const& victim)
    {
        return !markedByWearer && wearerAlive && WorthASoul(victim);
    }

    // The bolts the Use releases: one a soul held, at most the stack cap (5).
    std::uint32_t constexpr kMaxSouls = 5;

    constexpr std::uint32_t ReleaseCount(std::uint32_t souls)
    {
        return souls > kMaxSouls ? kMaxSouls : souls;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Ill-gotten Coin: a roll of 0-99 below 50 lands tails.
    constexpr bool CoinLandsTails(std::uint32_t roll)
    {
        return roll < 50;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cannonball Runner

    // Where the cannon stands: beside the wearer, on its left, this far out (radians from the facing).
    float constexpr kCannonSpawnDistance = 2.0f;
    float constexpr kCannonSpawnAngle = 1.5707964f;
    // How far the cannon reaches.
    float constexpr kCannonRange = 40.0f;
    // The cannon outlives the 10 sec Use by this long at most (its own timer; the Use's end despawns it first).
    std::uint32_t constexpr kCannonLingerMs = 1000;

    // A shot: the wearer lives, the target is one a payout may reach, within the cannon's range and in its sight.
    constexpr bool CannonFires(bool wearerAlive, PayoutTarget const& target, bool inRange, bool inSight)
    {
        return wearerAlive && PayoutReaches(target) && inRange && inSight;
    }
}

#endif
