/*
 * mod-dungeon-bosses, Dire Maul: the hard mode item effects (the Dire Maul gear stage, HANDOFF section 4.3). The ids
 * mirror apps/dbc-tools/source/items/dire_maul_hard_mode_effects.py and source/npcs/dire_maul/hard_mode_items.py (the
 * `dire_maul_items` reservation: spells 217040-217159, of which the hard mode items take 217090-217139; creatures
 * 301355-301359). The engine glue is dire_maul_hard_mode_items.cpp. DMG-HM1 wrote Alzzin's and Immol'thar's items;
 * DMG-HM2 appends King Gordok's below the last section (its own id slice, a new kDeclaredSlices row, its own enum
 * block). The dungeon build adds its own files to this folder: every name here carries the item, never a boss
 * mechanic's name.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/dire_maul_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the seed's growing and bloom times, reach and cap,
 * the shape's rating and speed, the vine's damage, time and jump reach, the spread's share and time, the gaze's damage,
 * the Cuffs' reach and cooldown, the Gavel's haste, the Chain's hit count and strike, the Pauldrons' health line,
 * guard and lockout. Only the pickers, the growth, the spread arithmetic, the interrupt stamp, the chain counter, the
 * crossing and the guards are script logic.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_HARD_MODE_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace DireMaulHardModeItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `dire_maul_items` (the Dire Maul gear stage); the copies of the scaled effects mint from
    // the `item_spell_copy` block, never from here.
    IdSlice constexpr kSpellsDireMaulItems{ 217040, 217159 };
    IdSlice constexpr kSpellsHardModeHm1{ 217090, 217119 };
    IdSlice constexpr kSpellsHardModeHm2{ 217120, 217139 };
    IdSlice constexpr kCreaturesDireMaulItems{ 301355, 301359 };

    // The spells the hard mode effects file declares, one row per WP (DMG-HM2 adds its own row).
    IdSlice constexpr kDeclaredSlices[] = {
        { 217090, 217101 },     // DMG-HM1: Alzzin and Immol'thar
        { 217120, 217126 },     // DMG-HM2: King Gordok
    };

    enum DireMaulHardModeItemSpells : std::uint32_t
    {
        // Alzzin the Wildshaper, The Nightmare Grove (DMG-HM1)
        SPELL_FEL_RIPE_SEED             = 217090,   // Fel-ripe Seed, Use: the seed aura
                                                    // (spell_dmaul_item_fel_ripe_seed)
        SPELL_FEL_RIPE_BLOOM            = 217091,   // the bloom heal (potency, scaled per tier)
        SPELL_WILDSHAPERS_HIDE          = 217092,   // Wildshaper's Hide, Equip: the proc aura
                                                    // (spell_dmaul_item_wildshapers_hide)
        SPELL_WILDSHAPERS_SHAPE         = 217093,   // the shape buff (a rating, scaled per tier;
                                                    // spell_dmaul_item_wildshapers_shape)
        SPELL_FELVINE_SCYTHE            = 217094,   // Felvine Scythe, Equip: the proc aura
                                                    // (spell_dmaul_item_felvine_scythe)
        SPELL_FELVINE                   = 217095,   // the vine (potency, scaled per tier; spell_dmaul_item_felvine)
        // Immol'thar, Chain Him Yourselves (DMG-HM1)
        SPELL_LINK_OF_THE_BINDING_CHAIN = 217096,   // Link of the Binding Chain, Use: the absorb (one spell for every
                                                    // tier; spell_dmaul_item_link_of_the_binding_chain)
        SPELL_BINDING_CHAIN             = 217097,   // the spread on the wearer (spell_dmaul_item_binding_chain)
        SPELL_EYE_OF_IMMOLTHAR          = 217098,   // Eye of Immol'thar, Equip: the proc aura
                                                    // (spell_dmaul_item_eye_of_immolthar)
        SPELL_GAZE_OF_IMMOLTHAR         = 217099,   // the eye on the target (spell_dmaul_item_gaze_of_immolthar)
        SPELL_GAZE_OF_IMMOLTHAR_HIT     = 217100,   // one gaze (potency, scaled per tier;
                                                    // spell_dmaul_item_gaze_of_immolthar_hit)
        SPELL_SUMMONERS_SEVERED_CUFFS   = 217101,   // Summoner's Severed Cuffs, Equip: the proc aura (one spell for
                                                    // every tier; spell_dmaul_item_summoners_severed_cuffs)
        // 217102-217119 spare (HM-1)
        // King Gordok, Da Court (DMG-HM2)
        SPELL_CHORUSHS_GAVEL            = 217120,   // Cho'Rush's Gavel, Equip: a plain aura (the interrupt hooks of
                                                    // spell_dmaul_item_chorushs_gavel_interrupts look for it)
        SPELL_ORDER_IN_DA_COURT         = 217121,   // the haste buff (a rating, scaled per tier)
        SPELL_CHAIN_OF_DA_COURT         = 217122,   // Chain of Da Court, Equip: the proc aura
                                                    // (spell_dmaul_item_chain_of_da_court)
        SPELL_CHAIN_LASH                = 217123,   // the fifth hit's strike (potency, scaled per tier)
        SPELL_KINGSLAYERS_PAULDRONS     = 217124,   // Kingslayer's Pauldrons, Equip: the proc aura (one spell for
                                                    // every tier; spell_dmaul_item_kingslayers_pauldrons)
        SPELL_KINGSLAYERS_DEFIANCE      = 217125,   // 20% less damage taken
        SPELL_DEFIANCE_SPENT            = 217126,   // the visible lockout
        // 217127-217139 spare (HM-2)
    };

    enum DireMaulHardModeItemCreatures : std::uint32_t
    {
        NPC_FEL_RIPE_SEED               = 301356,   // Fel-ripe Seed, look only (301357 kept for an eye, unused)
    };

    // Alzzin's wolf, the look of Wildshaper's Shape: the display of creature 4274, which the stock Dire Wolf Form
    // 22660 transforms him into (his wolf list 1149201).
    std::uint32_t constexpr kWildshapeDisplayId = 20180;

    // Every spell the hard mode effects file declares, a base id or one of its tier copies (the generated table).
    constexpr bool IsDeclared(std::uint32_t spellId)
    {
        for (IdSlice const& slice : kDeclaredSlices)
            if (slice.Contains(spellId))
                return true;
        return false;
    }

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
    // rolls, the others are refused. A cast is known by its Spell object, spell id and cast count (Spell::m_cast_count;
    // triggered spells all carry cast count 0) and its moment: a delayed (traveling) spell's launch moment
    // (Spell::GetDelayStart, the same for every target it reaches later), else the game time of the update the
    // immediate spell hits in. An event without a spell (an auto attack) has a null `spell`: every swing is its own
    // attempt. The scripts record the stamp in DoCheckProc, which the engine runs before the chance roll and the
    // internal cooldown's start: a cast's later targets never roll again (the Zul'Gurub CastStamp).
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
    // The enemy a damage payout lands on (the vine, the eye): alive, attackable by the wearer, already in combat (a
    // bonus never pulls), not under a crowd control that damage breaks, never a player or a unit a player controls (a
    // PvE hard mode item: nothing in duels or battlegrounds), and not carrying the same payout of the wearer's (any
    // tier: one vine, one eye per target per wearer).
    struct PayoutTarget
    {
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
        bool playerSide = false;
        bool alreadyMarked = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.alive && victim.attackable && victim.inCombat && !victim.breakableCrowdControl
            && !victim.playerSide && !victim.alreadyMarked;
    }

    // An enemy a jump may pick (the vine from a corpse): as PayoutReaches, but "in combat" is "fighting the wearer or
    // the group" (Engagement::IsEngagedWithOwnerOrGroup), and it must be in sight of the corpse and within the reach.
    struct EnemyCandidate
    {
        float distance = 0.0f;
        bool alive = false;
        bool attackable = false;
        bool engaged = false;
        bool inSight = false;
        bool playerSide = false;
        bool breakableCrowdControl = false;
        bool alreadyMarked = false;
    };

    constexpr bool EnemyEligible(EnemyCandidate const& enemy, float radius)
    {
        return enemy.alive && enemy.attackable && enemy.engaged && enemy.inSight && !enemy.playerSide
            && !enemy.breakableCrowdControl && !enemy.alreadyMarked && enemy.distance <= radius;
    }

    // The nearest eligible enemy's index, or -1. Ties keep the order the search found them in.
    inline int NearestEligible(std::vector<EnemyCandidate> const& enemies, float radius)
    {
        int best = -1;
        for (std::size_t i = 0; i < enemies.size(); ++i)
        {
            if (!EnemyEligible(enemies[i], radius))
                continue;
            if (best < 0 || enemies[i].distance < enemies[std::size_t(best)].distance)
                best = int(i);
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heal picks (the Seed's bloom, the Cuffs' copy): the injured allies, lowest health fraction first, at most
    // `count`. The script filters who may count (group members, pets or not, the reach, the sight) before it asks.
    struct Ally
    {
        std::uint64_t id = 0;
        std::uint32_t health = 0;
        std::uint32_t maxHealth = 0;
    };

    constexpr bool IsInjured(std::uint32_t health, std::uint32_t maxHealth)
    {
        return health > 0 && health < maxHealth;
    }

    // A's health fraction is below B's (cross-multiplied: no rounding).
    constexpr bool LowerHealthFraction(std::uint32_t healthA, std::uint32_t maxA, std::uint32_t healthB,
        std::uint32_t maxB)
    {
        return std::uint64_t(healthA) * maxB < std::uint64_t(healthB) * maxA;
    }

    // Stable: two allies at the same fraction keep the order the search found them in.
    inline std::vector<Ally> MostInjured(std::vector<Ally> allies, std::int32_t count)
    {
        allies.erase(std::remove_if(allies.begin(), allies.end(), [](Ally const& ally)
        {
            return !IsInjured(ally.health, ally.maxHealth);
        }), allies.end());
        std::stable_sort(allies.begin(), allies.end(), [](Ally const& a, Ally const& b)
        {
            return LowerHealthFraction(a.health, a.maxHealth, b.health, b.maxHealth);
        });
        std::size_t const cap = count > 0 ? std::size_t(count) : 0;
        if (allies.size() > cap)
            allies.resize(cap);
        return allies;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Fel-ripe Seed (G13 A)

    // The seed is planted this far in front of the wearer, collision-checked (at the feet: a wall or a ledge never
    // takes it).
    float constexpr kSeedDistance = 0.5f;
    // The seed's own despawn timer is the aura's duration plus this tail: the aura's end sends it away, the timer only
    // catches an aura that ended off its map (the wearer left).
    std::uint32_t constexpr kSeedTailMs = 1000;

    // Tick n (1-based, one a second) heals once the seed has grown: ticks 1 to `growSeconds` grow it (the 4th is the
    // bloom), ticks after heal, up to the aura's end. A tick past the last bloom second heals nothing (a tick the
    // engine adds at the very end).
    constexpr bool SeedHeals(std::uint32_t tickNumber, std::int32_t growSeconds, std::int32_t bloomSeconds)
    {
        if (growSeconds < 0 || bloomSeconds <= 0)
            return false;
        return tickNumber > std::uint32_t(growSeconds) && tickNumber <= std::uint32_t(growSeconds + bloomSeconds);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Wildshaper's Hide (hub ruling 117: a look only)

    // The wolf look shows only on a wearer in its own shape: never over a shapeshift, a transform or a mount.
    constexpr bool ShowWildshape(bool shapeshifted, bool transformed, bool mounted)
    {
        return !shapeshifted && !transformed && !mounted;
    }

    // On removal the look is undone only while it still shows (a later form or transform keeps its own).
    constexpr bool UndoWildshape(bool shown, std::uint32_t displayNow)
    {
        return shown && displayNow == kWildshapeDisplayId;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Felvine Scythe

    // The vine jumps when its target died (not when it ran out, was dispelled or the target left), with the wearer
    // alive on the target's map, and with at least one tick of time left (a jump with less would deal nothing). The
    // new vine keeps the remaining time, so a chain of deaths cannot run it forever.
    constexpr bool VineJumps(bool targetDied, bool wearerAlive, bool sameMap, std::int32_t remainingMs,
        std::int32_t tickMs)
    {
        return targetDied && wearerAlive && sameMap && tickMs > 0 && remainingMs >= tickMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Link of the Binding Chain (G14 A)

    // The kinds of damage the engine reports (DamageEffectType): only a direct hit, melee or spell, is held back.
    enum class HitKind : std::uint8_t
    {
        Direct,         // DIRECT_DAMAGE: melee and ranged weapon hits
        SpellDirect,    // SPELL_DIRECT_DAMAGE: spells and abilities
        Periodic,       // DOT
        Other,          // HEAL, NODAMAGE, SELF_DAMAGE
    };

    constexpr bool SpreadTakes(HitKind kind, bool fromWearer)
    {
        return (kind == HitKind::Direct || kind == HitKind::SpellDirect) && !fromWearer;
    }

    // The part of a hit that is held back: `pct` percent, rounded down (a 1 damage hit holds nothing back).
    constexpr std::uint32_t SpreadPart(std::uint32_t damage, std::int32_t pct)
    {
        if (pct <= 0)
            return 0;
        if (pct >= 100)
            return damage;
        return std::uint32_t(std::uint64_t(damage) * std::uint64_t(pct) / 100u);
    }

    // The held damage: the total still to deal and the ticks left to deal it in. A new part re-spreads the rest plus
    // the part over a fresh `ticks` ticks; each tick deals the rest over the ticks left (the last one all of it).
    struct Spread
    {
        std::uint64_t remaining = 0;
        std::uint32_t ticksLeft = 0;
    };

    constexpr Spread AddPart(Spread spread, std::uint32_t part, std::uint32_t ticks)
    {
        spread.remaining += part;
        spread.ticksLeft = ticks;
        return spread;
    }

    // The damage of the next tick. `lastTick` forces the rest out (the aura has no time for another tick).
    constexpr std::uint64_t SpreadTickAmount(Spread const& spread, bool lastTick)
    {
        if (spread.remaining == 0)
            return 0;
        if (lastTick || spread.ticksLeft <= 1)
            return spread.remaining;
        return spread.remaining / spread.ticksLeft;
    }

    constexpr Spread AfterTick(Spread spread, std::uint64_t dealt)
    {
        spread.remaining = dealt >= spread.remaining ? 0 : spread.remaining - dealt;
        if (spread.ticksLeft > 0)
            --spread.ticksLeft;
        return spread;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Eye of Immol'thar

    // Tick n of the eye deals n times the first (1 to `ticks`); a tick past the last (none should come) stays at the
    // last one's size.
    constexpr std::int32_t GazeGrowth(std::uint32_t tickNumber, std::int32_t ticks)
    {
        if (ticks <= 0)
            return 0;
        if (tickNumber == 0)
            return 1;
        return tickNumber > std::uint32_t(ticks) ? ticks : std::int32_t(tickNumber);
    }

    // The whole eye in first gazes: 1 + 2 + ... + ticks (36 for 8).
    constexpr std::int32_t GazeTotal(std::int32_t ticks)
    {
        return ticks <= 0 ? 0 : ticks * (ticks + 1) / 2;
    }

    // A gaze lands while the wearer is alive on the target's map and the target alive and attackable.
    constexpr bool GazeLands(bool wearerAlive, bool sameMap, bool targetAlive, bool attackable)
    {
        return wearerAlive && sameMap && targetAlive && attackable;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Summoner's Severed Cuffs (G15 A)

    // A cast that the Cuffs copy: the wearer's own (not triggered, not an item's), a spell that applies a periodic
    // heal aura, landed on a friendly unit.
    struct HotCast
    {
        bool ownCast = false;
        bool triggered = false;
        bool fromItem = false;
        bool appliesHealOverTime = false;
        bool friendlyTarget = false;
    };

    constexpr bool CuffsCopies(HotCast const& cast)
    {
        return cast.ownCast && !cast.triggered && !cast.fromItem && cast.appliesHealOverTime && cast.friendlyTarget;
    }

    // The cooldown starts only when a copy lands; `readyAtMs` 0 is "never used".
    constexpr bool CuffsReady(std::uint64_t nowMs, std::uint64_t readyAtMs)
    {
        return nowMs >= readyAtMs;
    }

    constexpr std::uint64_t CuffsReadyAt(std::uint64_t nowMs, std::int32_t cooldownSeconds)
    {
        return nowMs + std::uint64_t(cooldownSeconds > 0 ? cooldownSeconds : 0) * 1000u;
    }

    // The copy's ally: the most injured candidate (the script keeps only other group members, players, alive, within
    // the reach of the first target and in its sight, not carrying that heal from the wearer). 0 when nobody fits.
    inline std::uint64_t CuffsPick(std::vector<Ally> const& candidates)
    {
        std::vector<Ally> const picked = MostInjured(candidates, 1);
        return picked.empty() ? 0 : picked.front().id;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // King Gordok, Da Court (DMG-HM2)

    // Cho'Rush's Gavel (G11 A). No proc flag reports an interrupt, so the module watches two global hooks: a unit's
    // cast that is cancelled (OnSpellCastCancel) leaves a stamp when an interrupt effect could have been the cause,
    // and the wearer's own spell with an interrupt effect (OnSpellCast, which the engine runs after the cast's launch
    // phase, where Spell::EffectInterruptCast acts) is credited when a unit it hit carries a stamp of this same game
    // tick.

    // A cancelled cast an interrupt effect could have stopped (Spell::EffectInterruptCast's conditions): not stopped
    // by its own caster, a silenceable spell (PreventionType SILENCE) with the interrupt flag of its kind (a channel's
    // channel interrupt flag, a cast's interrupt flag), cast by a unit no player controls (a PvE item: duels and
    // battlegrounds count nothing).
    struct CancelledCast
    {
        bool bySelf = false;
        bool channeled = false;
        bool preventionSilence = false;
        bool interruptFlag = false;
        bool channelInterruptFlag = false;
        bool playerSide = false;
    };

    constexpr bool StampsInterrupt(CancelledCast const& cast)
    {
        if (cast.bySelf || cast.playerSide || !cast.preventionSilence)
            return false;
        return cast.channeled ? cast.channelInterruptFlag : cast.interruptFlag;
    }

    // The stamp on the unit whose cast was stopped: the game tick (ms) it happened in. 0 is "none".
    struct InterruptStamp
    {
        std::uint64_t tickMs = 0;
        std::uint32_t spellId = 0;
    };

    constexpr bool StampedThisTick(InterruptStamp const& stamp, std::uint64_t nowMs)
    {
        return stamp.tickMs != 0 && stamp.tickMs == nowMs;
    }

    // The wearer's spell is credited: a player's own cast (not a pet's: the hook sees the pet as the caster), the
    // wearer alive and wearing the Gavel (any tier), a spell with an interrupt effect, and a unit it hit (no miss)
    // stamped in this tick.
    struct InterruptCredit
    {
        bool casterIsPlayer = false;
        bool casterAlive = false;
        bool wearsGavel = false;
        bool spellInterrupts = false;
        bool hitStampedTarget = false;
    };

    constexpr bool GavelCredits(InterruptCredit const& credit)
    {
        return credit.casterIsPlayer && credit.casterAlive && credit.wearsGavel && credit.spellInterrupts
            && credit.hitStampedTarget;
    }

    // Chain of Da Court (G16 A): one counter per wearer. A landed hit on the counted target adds one; one on another
    // target restarts the count there at one; misses raise no event (neither count nor reset). The `every`th hit
    // strikes and the count starts again at zero on the same target.
    struct ChainCount
    {
        std::uint64_t target = 0;
        std::uint32_t count = 0;
    };

    struct ChainStep
    {
        ChainCount next;
        bool strike = false;
    };

    constexpr ChainStep CountChainHit(ChainCount current, std::uint64_t target, std::int32_t every)
    {
        ChainStep step;
        if (target == 0 || every <= 0)
        {
            step.next = current;
            return step;
        }
        step.next.target = target;
        step.next.count = current.target == target ? current.count + 1 : 1;
        if (step.next.count >= std::uint32_t(every))
        {
            step.strike = true;
            step.next.count = 0;
        }
        return step;
    }

    // Kingslayer's Pauldrons (G17 A): the damage of `damage` that left the wearer alive at `healthAfter` took it from
    // `linePct` percent of `maxHealth` or more to below it, and the lockout is not on.
    constexpr bool PauldronsTrigger(std::uint32_t healthAfter, std::uint32_t damage, std::uint32_t maxHealth,
        std::int32_t linePct, bool lockedOut)
    {
        if (lockedOut || !maxHealth || !healthAfter || !damage || linePct <= 0)
            return false;
        std::uint64_t const line = std::uint64_t(maxHealth) * std::uint64_t(linePct);
        std::uint64_t const after = std::uint64_t(healthAfter) * 100u;
        std::uint64_t const before = (std::uint64_t(healthAfter) + damage) * 100u;
        return after < line && before >= line;
    }
}

#endif
