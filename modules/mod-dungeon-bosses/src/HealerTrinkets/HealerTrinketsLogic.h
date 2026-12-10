/*
 * mod-dungeon-bosses: the healer trinket effects (healer trinket effects stage 1, 2026-12-09; user pick A for all
 * four). The ids mirror apps/dbc-tools/source/items/ragefire_chasm_effects.py (213508-213509),
 * blackrock_depths_effects.py (206854-206857), scarlet_monastery_effects.py (212024-212025) and the Martyr's Reliquary
 * block of zul_farrak_effects.py (213809); each sits in its dungeon's `<dungeon>_items` reservation. The engine glue
 * is healer_trinkets.cpp; the script names keep their dungeon's prefix (spell_rfc_item_, spell_brd_item_,
 * spell_sm_item_, spell_zf_item_).
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/healer_trinkets_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, the haste
 * rating, the ember's health threshold (Smoldering Ember's effect 1 amount), the heals' potency, the healing bonus and
 * its charges, the Reliquary's health cost (its effect 2 amount). Only the "helpful spell" rule, the one-roll-per-cast
 * bookkeeping, the self-only test and the burst, save and cost decisions are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_HEALER_TRINKETS_LOGIC_H
#define MOD_DUNGEON_BOSSES_HEALER_TRINKETS_LOGIC_H

#include "ItemSpellCopies.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace HealerTrinkets
{
    enum HealerTrinketSpells : std::uint32_t
    {
        // Ragefire Chasm (`ragefire_chasm_items` 213500-213539)
        SPELL_SHARD_OF_THE_BLOOD_FILLED_ORB = 213508,   // Equip: PROC_TRIGGER_SPELL
                                                        // (spell_rfc_item_shard_of_the_blood_filled_orb)
        SPELL_ORBS_QUICKENING               = 213509,   // the Haste rating buff (pure data)
        // Blackrock Depths (`blackrock_depths_items` 206830-206899)
        SPELL_UNDYING_EMBER                 = 206854,   // Equip: PROC_TRIGGER_SPELL (spell_brd_item_undying_ember)
        SPELL_SMOLDERING_EMBER              = 206855,   // the ember on the ally (spell_brd_item_smoldering_ember)
        SPELL_EMBERS_REBIRTH                = 206856,   // the burst's heal, cast by the ally for the wearer
        SPELL_BURNT_OUT                     = 206857,   // the wearer's 30 sec lockout (one spell for every tier)
        // Scarlet Monastery (`scarlet_monastery_items` 212000-212099)
        SPELL_WHITEMANES_VIGIL              = 212024,   // Use: the cheat death (spell_sm_item_whitemanes_vigil)
        SPELL_VIGILS_MERCY                  = 212025,   // the save's heal, cast by the ally for the wearer
        // Zul'Farrak (`zul_farrak_items` 213800-213839)
        SPELL_MARTYRS_RELIQUARY             = 213809,   // Use: health cost + healing done
                                                        // (spell_zf_item_martyrs_reliquary, a spell and aura pair)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Wailing Caverns and Stockade items' CastStamp, copied). An area
    // spell reaches a proc check once per target it hits, all with the same Spell object; the object's address, id and
    // cast count group the hits, and `moment` (a delayed spell's launch moment, else the game time of the update the
    // spell hits in) pins the cast in time against address reuse. An event without a spell has a null `spell`: every
    // one is its own attempt. The scripts record the stamp in DoCheckProc, before the engine's roll, for the first
    // target that passes the helpful rule.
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
    // Self-only spells (user decision 2026-12-09, option B): a spell that can only ever land on its caster (a seal, a
    // form, a mount, tracking, a craft, a self-only buff such as Inner Fire) is not a helpful spell. Read from the
    // spell's effects: every present effect's implicit targets are none or TARGET_UNIT_CASTER. One effect that can
    // take another unit (a single target ally, a party or raid area, a chain) makes the spell count, also when it is
    // cast on the wearer itself (a Flash Heal on yourself counts). Only the target shape matters, not the effect.
    std::uint32_t constexpr kTargetNone = 0;            // SharedDefines.h Targets
    std::uint32_t constexpr kTargetUnitCaster = 1;      // TARGET_UNIT_CASTER
    std::size_t constexpr kMaxSpellEffects = 3;

    struct EffectTargets
    {
        bool present = false;           // the effect exists (SpellEffectInfo::IsEffect)
        std::uint32_t targetA = kTargetNone;
        std::uint32_t targetB = kTargetNone;
    };

    constexpr bool IsCasterOnlyTarget(std::uint32_t target)
    {
        return target == kTargetNone || target == kTargetUnitCaster;
    }

    // True when the spell has at least one effect and every effect lands on the caster only.
    constexpr bool IsSelfOnlySpell(std::array<EffectTargets, kMaxSpellEffects> const& effects)
    {
        bool any = false;
        for (EffectTargets const& effect : effects)
        {
            if (!effect.present)
                continue;

            any = true;
            if (!IsCasterOnlyTarget(effect.targetA) || !IsCasterOnlyTarget(effect.targetB))
                return false;
        }
        return any;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // "Your helpful spells" (user ruling 2026-12-09, option B on 2026-12-09): a landed positive spell the wearer itself
    // cast (not another unit's, never an item's: a Use, a potion, a grenade), the wearer alive, on a living friendly
    // unit (the wearer included), and not a self-only spell. The proc flags already keep landed positive magic and none
    // class casts; periodic ticks and triggered spells never reach the check (no TRIGGERED_CAN_PROC).
    struct HelpfulCast
    {
        bool actorIsWearer = false;
        bool wearerAlive = false;
        bool fromItem = false;
        bool selfOnlySpell = false;     // IsSelfOnlySpell of the cast spell
        bool targetExists = false;
        bool targetAlive = false;
        bool targetFriendly = false;    // the wearer itself, or a unit friendly to it
    };

    constexpr bool IsHelpfulCast(HelpfulCast const& cast)
    {
        return cast.actorIsWearer && cast.wearerAlive && !cast.fromItem && !cast.selfOnlySpell && cast.targetExists
            && cast.targetAlive && cast.targetFriendly;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Undying Ember

    // A new ember: a helpful cast while the wearer is not Burnt Out (no embers during the lockout).
    constexpr bool EmberPlaced(HelpfulCast const& cast, bool wearerBurntOut)
    {
        return IsHelpfulCast(cast) && !wearerBurntOut;
    }

    // What the burst check reads, after the hit has landed (the engine runs TAKEN_DAMAGE procs after the damage).
    struct EmberState
    {
        bool allyAlive = false;
        bool belowThreshold = false;    // the ally's health below the ember's threshold percent
        bool wearerFound = false;       // the ember's caster on the ally's map
        bool wearerAlive = false;
        bool wearerBurntOut = false;
    };

    // The ember bursts when the ally lives below the threshold and the wearer is there, alive and not Burnt Out (the
    // heal is the wearer's: the engine drops a heal whose original caster is gone).
    constexpr bool EmberBursts(EmberState const& state)
    {
        return state.allyAlive && state.belowThreshold && state.wearerFound && state.wearerAlive
            && !state.wearerBurntOut;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Whitemane's Vigil

    // The part of a blow the vigil absorbs (user decision 2026-12-09): only what would kill, so the unit is left at 1
    // health, then healed. `otherAbsorbs` is what the unit's other absorbs (shields, Mana Shield) can still take of
    // the blow's school (review finding 1): the engine sorts most absorbs in no set order, so the vigil may see the
    // blow before a shield does; a blow those absorbs stop is not lethal and the vigil stays. 0 when the blow does not
    // kill, or for a player off the map's bounds (a fall off the world kills anyway, Spirit of Redemption's guard).
    constexpr std::uint32_t VigilAbsorb(std::uint32_t damage, std::uint64_t otherAbsorbs, std::uint32_t health,
        bool outOfBounds)
    {
        if (outOfBounds || health == 0 || std::uint64_t(damage) <= otherAbsorbs)
            return 0;

        std::uint64_t const through = std::uint64_t(damage) - otherAbsorbs;
        if (through < health)
            return 0;

        return std::uint32_t(through - (std::uint64_t(health) - 1u));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Martyr's Reliquary

    // The health the wearer gives up: `pct` of its maximum health, never so much it drops below 1 (the cost cannot
    // kill). 0 for a wearer already at 1 health.
    constexpr std::uint32_t ReliquaryCost(std::uint32_t maxHealth, std::uint32_t health, std::int32_t pct)
    {
        if (pct <= 0 || health <= 1)
            return 0;

        std::uint64_t const wanted = std::uint64_t(maxHealth) * std::uint64_t(pct) / 100u;
        std::uint64_t const room = std::uint64_t(health) - 1u;
        return std::uint32_t(wanted < room ? wanted : room);
    }
}

#endif
