/*
 * mod-dungeon-bosses, Razorfen Kraul: the hard mode item effects (the Razorfen Kraul gear stage, RKG-HM, HANDOFF
 * section 4.3): Charlga Razorflank's Jawbone of the Risen Crone, Bulwark of the Boar God and Vial of Tainted Blood.
 * The ids mirror apps/dbc-tools/source/items/razorfen_kraul_hard_mode_effects.py (the `razorfen_kraul_items`
 * reservation: spells 218660-218759, of which the hard mode items take 218690-218719; creatures 301365-301369, none
 * used here). The engine glue is razorfen_kraul_hard_mode_items.cpp. The dungeon build adds its own files to this
 * folder: every name here carries the item, never a boss mechanic's name (Charlga's tainted pools, her Swollen and the
 * build's trigger Vial of Tainted Blood are other things with the same names).
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/razorfen_kraul_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the well's damage, circle, tick and duration,
 * Swollen's percents and duration, the Vial's damage done, the burn's share and tick. Only the once-per-cast stamp,
 * the payout and well rules, the one-well rule, Swollen's refresh rule and the burn's landing and tick are script
 * logic.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_HARD_MODE_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstddef>
#include <cstdint>

namespace RazorfenKraulHardModeItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `razorfen_kraul_items` (the Razorfen Kraul gear stage); the copies of the scaled effects
    // mint from the item spell copy pools, never from here.
    IdSlice constexpr kSpellsRazorfenKraulItems{ 218660, 218759 };
    IdSlice constexpr kSpellsHardMode{ 218690, 218719 };
    IdSlice constexpr kCreaturesRazorfenKraulItems{ 301365, 301369 };

    // The spells the hard mode effects file declares (218696-218719 spare).
    IdSlice constexpr kDeclaredSpells{ 218690, 218695 };

    enum RazorfenKraulHardModeItemSpells : std::uint32_t
    {
        // Charlga Razorflank, The Plagued Well
        SPELL_JAWBONE_OF_THE_RISEN_CRONE = 218690,  // Jawbone of the Risen Crone, Equip: the proc aura
                                                    // (spell_rfk_item_jawbone_of_the_risen_crone)
        SPELL_TAINTED_WELL               = 218691,  // the well at the spot (potency, scaled per tier;
                                                    // spell_rfk_item_tainted_well)
        SPELL_BULWARK_OF_THE_BOAR_GOD    = 218692,  // Bulwark of the Boar God, Equip: the block proc (data only)
        SPELL_SWOLLEN                    = 218693,  // +5% damage done and +20% scale for 10 sec (percents: every
                                                    // tier)
        SPELL_VIAL_OF_TAINTED_BLOOD      = 218694,  // Vial of Tainted Blood, Use: +15% damage done for 20 sec
                                                    // (spell_rfk_item_vial_of_tainted_blood)
        SPELL_TAINTED_BLOOD              = 218695,  // the burn on the wearer: 2% of maximum health every 2 sec
    };

    // Every spell the hard mode effects file declares.
    constexpr bool IsDeclared(std::uint32_t spellId)
    {
        return kDeclaredSpells.Contains(spellId);
    }

    // A declared spell or one of its tier copies (the generated table).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        if (IsDeclared(spellId))
            return true;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return IsDeclared(copy.base);

        return false;
    }

    // The declared spell a base id or a tier copy stands for (itself when it is no copy).
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return copy.base;

        return spellId;
    }

    // Every id of `baseId`'s family across the tiers (the base and each copy of it), for "any tier" checks. At most
    // `cap` ids are written; the count is returned.
    constexpr std::size_t TierIdsOf(std::uint32_t baseId, std::uint32_t* out, std::size_t cap)
    {
        std::size_t n = 0;
        if (n < cap)
            out[n++] = baseId;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.base == baseId && n < cap)
                out[n++] = copy.copy;

        return n;
    }

    // The hard mode ladder has four tiers (71 / 81 / 91 / 101): the base and three copies.
    std::size_t constexpr kMaxTiers = 4;

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5): every target a cast reaches raises its own proc event; the first one
    // that passes the effect's own rule rolls, the others are refused. A cast is known by its Spell object, spell id
    // and cast count (Spell::m_cast_count) and its moment: a delayed (traveling) spell's launch moment
    // (Spell::GetDelayStart, the same for every target it reaches later), else the game time of the update the
    // immediate spell hits in. An event without a spell has a null `spell`: every such event is its own attempt. The
    // script records the stamp in DoCheckProc, which the engine runs before the chance roll and the internal
    // cooldown's start (the Zul'Gurub CastStamp).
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

    // The cast's one roll: true the first time a cast reaches it (the stamp is recorded), false for the cast's later
    // targets.
    constexpr bool TakeRoll(CastStamp& rolled, CastStamp const& now)
    {
        if (SameCast(rolled, now))
            return false;

        rolled = now;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The enemy a damage payout reaches (the Jawbone's target at the proc, each enemy standing in the well): alive,
    // attackable by the wearer, already in combat (a bonus never pulls), not under a crowd control that damage breaks,
    // never a player or a unit a player controls (a PvE hard mode item: nothing in duels or battlegrounds).
    struct PayoutTarget
    {
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
        bool playerSide = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.alive && victim.attackable && victim.inCombat && !victim.breakableCrowdControl
            && !victim.playerSide;
    }

    // The well's area check (DoCheckAreaTarget, rerun at every target update of the dynobject aura): an enemy inside
    // the circle takes the ticks while it passes the payout rule and sees the well. The well ignores the wearer's line
    // of sight (the wearer may stand anywhere), so the well's own sight is the only one that counts (Stockade m1).
    constexpr bool WellHolds(PayoutTarget const& enemy, bool inSightOfWell)
    {
        return PayoutReaches(enemy) && inSightOfWell;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The well's spot: the target's position at the proc, kept by value (it never follows the target; the target's
    // death or departure after the proc changes nothing).
    struct WellSpot
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // The one-well rule: a wearer opens no well while its last one is still open. The spell_proc internal cooldown
    // (10 sec) already outlasts the well (8 sec); this keeps the rule if either number is retuned. The end time is
    // remembered only after the well actually opened (its dynobject exists).
    std::int32_t constexpr kWellFallbackMs = 8000;     // the doc's 8 sec, for a well spell with no duration

    constexpr std::uint64_t WellEndsAt(std::uint64_t openedMs, std::int32_t wellDurationMs)
    {
        return openedMs + static_cast<std::uint64_t>(wellDurationMs > 0 ? wellDurationMs : kWellFallbackMs);
    }

    constexpr bool MayOpenWell(std::uint64_t nowMs, std::uint64_t lastWellEndsMs)
    {
        return nowMs >= lastWellEndsMs;
    }

    // The Jawbone's proc check (DoCheckProc, before the engine's chance roll): the filters first, then the cast's one
    // roll, as the Volatile Flask does (RKG-R m2). A target the payout rule refuses (a sheep, an enemy out of combat)
    // or a hit while this wearer's well is still open never spends the roll, so a later target of the same cast that
    // passes still rolls.
    constexpr bool JawboneRolls(CastStamp& rolled, CastStamp const& now, std::uint64_t nowMs,
                                std::uint64_t lastWellEndsMs, PayoutTarget const& victim)
    {
        if (!MayOpenWell(nowMs, lastWellEndsMs) || !PayoutReaches(victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Swollen (the Bulwark's buff; pure data, the engine's own refresh): no stack (CumulativeAura 0), so a new proc
    // by the same wearer keeps one stack and refreshes the duration. Its percent is the aura's amount, the same on
    // every tier.
    constexpr std::uint8_t SwollenStacksAfterProc(std::uint8_t stacks, std::uint8_t cap)
    {
        std::uint8_t const limit = cap == 0 ? 1 : cap;
        return stacks >= limit ? limit : static_cast<std::uint8_t>(stacks + 1);
    }

    constexpr std::int32_t SwollenDamagePct(std::uint8_t stacks, std::int32_t pct)
    {
        return static_cast<std::int32_t>(stacks) * pct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Vial's burn (G12 A): it lands one update after the damage buff landed, from the wearer's event queue, when
    // the wearer is still in the world, alive and on the map instance it drank on. It is the wearer's own aura, so
    // clicking the buff off, an immunity or a dispel never ends it (the spell data: no dispel type, NO_IMMUNITIES,
    // NO_AURA_CANCEL).
    struct BurnStart
    {
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
    };

    struct BurnLanding
    {
        bool wearerInWorld = false;
        bool wearerAlive = false;
        std::uint32_t wearerMapId = 0;
        std::uint32_t wearerInstanceId = 0;
    };

    constexpr bool BurnLands(BurnStart const& start, BurnLanding const& now)
    {
        return now.wearerInWorld && now.wearerAlive && now.wearerMapId == start.mapId
            && now.wearerInstanceId == start.instanceId;
    }

    // One tick of a PERIODIC_DAMAGE_PERCENT aura: `pct` of maximum health, rounded up (the engine's
    // AuraEffect::HandlePeriodicDamageAurasTick ceils it, so ten 10% ticks always kill). No damage taken modifier and
    // no armor applies to the percent branch. The burn is physical (RKG-R M1), so no partial resist and no school
    // ward shrinks it (Unit::CalcAbsorbResist rolls resists for magic schools only); an all-school absorb (Power
    // Word: Shield) still takes a tick.
    constexpr std::uint32_t BurnTickDamage(std::uint32_t maxHealth, std::uint32_t pct)
    {
        std::uint64_t const scaled = static_cast<std::uint64_t>(maxHealth) * pct;
        return static_cast<std::uint32_t>((scaled + 99) / 100);
    }

    // The ticks a burn of `durationMs` deals at `amplitudeMs` with no haste (the wearer's spell haste shortens the
    // tick and the engine pays the leftover on the last one, so the share grows with haste).
    constexpr std::int32_t BurnTicks(std::int32_t durationMs, std::int32_t amplitudeMs)
    {
        return amplitudeMs > 0 && durationMs > 0 ? durationMs / amplitudeMs : 0;
    }
}

#endif
