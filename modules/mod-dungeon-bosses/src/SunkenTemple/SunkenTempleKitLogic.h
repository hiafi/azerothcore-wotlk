/*
 * mod-dungeon-bosses, Sunken Temple: the pure half of SunkenTempleKit (KT-ST; handoff sections 3.4 and 3.11 P10;
 * FACTS-FRAMEWORK section 8 P10; designer spec "The Defenders outside the hard mode" and "Hard mode"). No engine
 * headers; host-tested by tests/sunk_kit_test.cpp. The engine half is SunkenTempleKit.h. Owned by KT-ST until it
 * reports, then by the orchestrator (a WP asks for a change in its report). Never write a local copy of these.
 *
 * P10, one Defender signature in three places: the six statue Defenders (D8), the six pit Defenders of The Wardens
 * Return (D7H, the heroic values) and Atal'alarion's taken powers (D7H, his own cadence):
 *
 *   DefenderPower       the six signatures in the Altar's order: Gasher's Rending Strikes, Zul'Lor's Frailty, Zolo's
 *                       Forked Lightning, Loro's Shield Wall, Hukku's Shadow Bolt Volley, Mijan's Healing Ward
 *   PowerOfEntry        the stock statue entry (5712-5717) to its power
 *   *Values             one struct per power: the designer's numbers plus the caller's spell ids (0 until set)
 *   Statue* / Taken*    the designer's presets: a statue Defender on normal or heroic (a pit Defender is the heroic
 *                       one), and Atal'alarion's taken power (spec table "Atal'alarion, once he dies")
 *   RendingStacksAfter  one more bleed stack, at most the cap (0: none)
 *   ForkChain           Forked Lightning's targets: the first, then everyone within forkYd of anyone hit (transitive)
 *   ShieldWallScaled    a hit from the front, less reducePct
 *   WardHealAmount      a Healing Ward tick: pct of the owner's maximum health, rounded, at least 1
 *   PowerClock          one power's cadence (first after firstMs, then every everyMs; a delay for a busy caster)
 *   MsToCycleOffset     Atal'alarion's 20 s cycle: the wait from a point in the cycle to a power's offset in it
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_KIT_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_KIT_LOGIC_H

#include "DungeonKitMath.h"
#include "SunkenTempleRework.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace SunkenTempleKit
{
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // The six powers
    // ----------------------------------------------------------------------------------------------------------------

    // In the Altar's order (the pit Defenders land in it; the hard mode's chain order).
    enum class DefenderPower : std::uint8_t
    {
        RendingStrikes = 0,     // Gasher
        Frailty = 1,            // Zul'Lor
        ForkedLightning = 2,    // Zolo
        ShieldWall = 3,         // Loro
        Volley = 4,             // Hukku
        HealingWard = 5         // Mijan
    };

    inline constexpr std::size_t kDefenderPowerCount = 6;
    inline constexpr std::array<char const*, kDefenderPowerCount> kDefenderPowerNames{ { "rending-strikes", "frailty",
        "forked-lightning", "shield-wall", "volley", "healing-ward" } };
    inline constexpr std::array<char const*, kDefenderPowerCount> kDefenderNames{ { "gasher", "zul-lor", "zolo", "loro",
        "hukku", "mijan" } };
    // The stock statue Defenders in the same order: S0's table (statue 1 to 6 = the chain order; FACTS-STOCK 5713
    // Gasher, 5716 Zul'Lor, 5712 Zolo, 5714 Loro, 5715 Hukku, 5717 Mijan).
    inline constexpr auto const& kStatueDefenderEntries = SunkenTempleRework::kDefenderEntries;
    static_assert(SunkenTempleRework::kStatueCount == kDefenderPowerCount, "one power per statue Defender");

    constexpr std::uint8_t PowerIndex(DefenderPower p)
    {
        return static_cast<std::uint8_t>(p);
    }

    constexpr std::uint8_t PowerBit(DefenderPower p)
    {
        return static_cast<std::uint8_t>(1u << PowerIndex(p));
    }

    inline constexpr std::uint8_t kAllDefenderPowers = 0x3F;

    constexpr char const* PowerName(DefenderPower p)
    {
        return PowerIndex(p) < kDefenderPowerCount ? kDefenderPowerNames[PowerIndex(p)] : "none";
    }

    constexpr char const* DefenderName(DefenderPower p)
    {
        return PowerIndex(p) < kDefenderPowerCount ? kDefenderNames[PowerIndex(p)] : "none";
    }

    // The Altar's order: the n-th Defender (0-5) brings this power.
    constexpr std::optional<DefenderPower> PowerAt(std::size_t order)
    {
        if (order >= kDefenderPowerCount)
            return std::nullopt;
        return static_cast<DefenderPower>(order);
    }

    // The stock statue entry's power (nullopt: not a statue Defender).
    constexpr std::optional<DefenderPower> PowerOfEntry(std::uint32_t entry)
    {
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
            if (kStatueDefenderEntries[i] == entry)
                return static_cast<DefenderPower>(i);
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The values, one struct per power (the caller fills the spell and entry ids of its own slice)
    // ----------------------------------------------------------------------------------------------------------------

    // Every power's cadence (PowerClock): the first after firstMs from the arm (or the take), then every everyMs.
    struct Cadence
    {
        std::uint32_t firstMs = 0;
        std::uint32_t everyMs = 0;          // 0: once (or passive: Shield Wall)
    };

    // Gasher: each Strike leaves one more stack of a bleed on its target (the tank) that stays until the owner dies
    // (Atal'alarion: until a bind clears it). The bleed's damage is the data's (a refflat periodic per stack, the
    // aura's amount times its stacks).
    struct RendingValues
    {
        std::uint32_t strikeSpell = 0;      // the Strike copy (0: the bleed alone)
        std::uint32_t bleedSpell = 0;       // the stacking bleed aura
        float pctPerStack = 0.5f;           // per 2 s a stack (the data's number; here for the pins)
        std::uint32_t tickMs = 2000;
        std::uint32_t maxStacks = 5;        // 0: no cap (255 at most, the aura's byte)
        Cadence cadence{ 4000, 6000 };
    };

    // Zul'Lor: a cast bar, then more damage taken on everyone within radiusYd (Magic, dispelled by the bots).
    struct FrailtyValues
    {
        std::uint32_t castSpell = 0;        // the bar (a no-effect cast; the kit lands the debuff)
        std::uint32_t debuffSpell = 0;      // more damage taken, Magic
        float damageTakenPct = 15.f;        // the data's number (here for the pins)
        std::uint32_t castMs = 2000;
        std::uint32_t durationMs = 15000;
        float radiusYd = 30.f;
        std::uint8_t dispelPriority = 2;
        Cadence cadence{ 3000, 12000 };
    };

    // Zolo: instant on a random player, forking to every player within forkYd of one it hits (a Spread answers it).
    struct ForkValues
    {
        std::uint32_t spell = 0;            // the bolt's look, cast at the first target (0: none)
        std::uint32_t resolveSpell = 0;     // the registry hit's spell (the dungeon copy; 0: by school)
        float pct = 20.f;                   // each target, % of the reference non-tank row
        float forkYd = 8.f;
        float zBandYd = 6.f;
        std::uint8_t school = 3;            // SPELL_SCHOOL_NATURE
        std::uint32_t tag = 0;
        bool botSpread = true;              // the bots' persistent Spread of forkYd while the power is held
        Cadence cadence{ 5000, 10000 };
    };

    // Loro: hits from his front half deal reducePct less (positioning: fight him from behind).
    struct ShieldWallValues
    {
        std::uint32_t lookAura = 0;         // the Shield Wall look on the owner (0: none)
        float reducePct = 75.f;
        float arcDeg = 180.f;               // the front arc
        float judgeRadiusYd = 12.f;         // the bots' rule: a no-damage persistent Cone (Mol'dar's Door shape)
        std::uint32_t judgeTickMs = 1000;
        std::uint32_t tag = 0;
    };

    // Hukku: a kickable cast bar, then a hit on everyone of the fight.
    struct VolleyValues
    {
        std::uint32_t castSpell = 0;        // the bar (a no-effect cast; the registry lands the hit)
        std::uint32_t resolveSpell = 0;     // the registry hit's spell (the dungeon copy; 0: by school)
        float pct = 20.f;                   // % of the reference non-tank row (the tank the same % of the tank row)
        std::uint32_t castMs = 3000;
        float rangeYd = 60.f;               // everyone present within this of the owner
        std::uint8_t school = 5;            // SPELL_SCHOOL_SHADOW
        std::uint8_t kickPriority = 3;
        std::uint32_t tag = 0;
        Cadence cadence{ 6000, 12000 };
    };

    // Mijan: a ward that heals its owner pct of the maximum every tickMs until killed (or its life ends).
    struct WardValues
    {
        std::uint32_t wardEntry = 0;
        std::uint32_t healSpell = 0;        // the heal's look and log (bp0 = the amount; 0: a plain heal)
        float healPct = 3.f;
        std::uint32_t tickMs = 2000;
        std::uint32_t lifeMs = 30000;       // 0: until killed
        std::uint32_t wardHealth = 2000;    // 0: the template's
        float spawnYd = 6.f;                // beside the owner
        std::int8_t targetPriority = 3;     // the bots' kill target (TargetEntry by entry, Who::Dps)
        Cadence cadence{ 8000, 15000 };
    };

    // Every power's values (a statue Defender uses one; Atal'alarion all six as he takes them).
    struct DefenderKit
    {
        RendingValues rending;
        FrailtyValues frailty;
        ForkValues fork;
        ShieldWallValues wall;
        VolleyValues volley;
        WardValues ward;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The designer's presets (spec "The Defenders outside the hard mode" table; "Hard mode" table). Spell and entry
    // ids stay 0: the caller sets its own.
    // ----------------------------------------------------------------------------------------------------------------

    // Atal'alarion's 20 s cycle with everything taken (spec): Frailty cast at 0, Lightning at 4 and 14, the ward at 10,
    // the Volley cast at 17 (his own Tremor at 6, Slam at 12 and Let the Blood Flow at 16 are D7's). Index 0 (16 s) is
    // only a placeholder clock for Rending: the taken bleed stacks on each of his landed swings (R-1 ruling 6 A; D7H
    // drives it, not this offset).
    inline constexpr std::uint32_t kTakenCycleMs = 20000;
    inline constexpr std::array<std::uint32_t, kDefenderPowerCount> kTakenCycleOffsetMs{ { 16000, 0, 4000, 0, 17000,
        10000 } };

    // A statue Defender (heroic = the pit Defender: "his whole kit from his own pull, at its heroic values").
    constexpr DefenderKit StatueDefenderKit(bool heroic)
    {
        DefenderKit k;
        k.rending.pctPerStack = heroic ? 1.f : 0.5f;
        k.rending.maxStacks = heroic ? 0u : 5u;
        k.frailty.damageTakenPct = heroic ? 25.f : 15.f;
        k.fork.pct = heroic ? 30.f : 20.f;
        k.volley.pct = heroic ? 40.f : 20.f;
        k.ward.lifeMs = heroic ? 0u : 30000u;
        k.ward.wardHealth = heroic ? 5000u : 2000u;
        return k;
    }

    // Atal'alarion's taken powers (hard mode, heroic values): Frailty and the Volley every 20 s, Lightning every 10 s,
    // a ward every 20 s healing 1% a 2 s, the bleed on his own landed strikes (D7H's swing hook, ruling 6 A; the 20 s
    // Rending clock here is a placeholder the hard mode overrides; a bind clears the bleed).
    constexpr DefenderKit TakenDefenderKit()
    {
        DefenderKit k = StatueDefenderKit(true);
        k.rending.cadence = { kTakenCycleOffsetMs[0], kTakenCycleMs };
        k.frailty.cadence = { kTakenCycleOffsetMs[1], kTakenCycleMs };
        k.fork.cadence = { kTakenCycleOffsetMs[2], 10000 };
        k.volley.cadence = { kTakenCycleOffsetMs[4], kTakenCycleMs };
        k.ward.cadence = { kTakenCycleOffsetMs[5], kTakenCycleMs };
        k.ward.healPct = 1.f;
        return k;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // One more bleed stack: at most `cap` (0: no cap), never above 255 (the aura's stack byte).
    constexpr std::uint32_t RendingStacksAfter(std::uint32_t current, std::uint32_t cap)
    {
        std::uint32_t const limit = cap ? (cap < 255u ? cap : 255u) : 255u;
        return current >= limit ? limit : current + 1;
    }

    // The bleed's damage a tick at `stacks` (% of the reference row the data deals: the per-stack amount times stacks).
    constexpr float RendingTickPct(std::uint32_t stacks, float pctPerStack)
    {
        return float(stacks) * pctPerStack;
    }

    struct ForkPoint
    {
        Vec2 at;
        float z = 0.f;
    };

    // Forked Lightning's targets: `first`, then every point within forkYd (2D, edges count) and zBand of any point
    // already hit, transitively; in the order they are reached (breadth first, ties by index). Empty when `first` is
    // out of range.
    inline std::vector<std::size_t> ForkChain(std::span<ForkPoint const> points, std::size_t first, float forkYd,
        float zBand)
    {
        std::vector<std::size_t> hit;
        if (first >= points.size())
            return hit;
        std::vector<bool> taken(points.size(), false);
        taken[first] = true;
        hit.push_back(first);
        for (std::size_t head = 0; head < hit.size(); ++head)
        {
            ForkPoint const& from = points[hit[head]];
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                if (taken[i] || std::fabs(points[i].z - from.z) > zBand
                    || DungeonKit::Distance(points[i].at, from.at) > forkYd + 1e-3f)
                    continue;
                taken[i] = true;
                hit.push_back(i);
            }
        }
        return hit;
    }

    // A hit on the owner from his front (fromFront) deals reducePct less (clamped to 0-100), rounded to the nearest.
    constexpr std::uint32_t ShieldWallScaled(std::uint32_t damage, bool fromFront, float reducePct)
    {
        if (!fromFront || reducePct <= 0.f)
            return damage;
        if (reducePct >= 100.f)
            return 0;
        double const kept = double(damage) * (100.0 - double(reducePct)) / 100.0;
        return static_cast<std::uint32_t>(kept + 0.5);
    }

    // A Healing Ward tick: pct of `maxHealth`, rounded, at least 1 when pct > 0 and the owner has health.
    constexpr std::uint32_t WardHealAmount(std::uint32_t maxHealth, float pct)
    {
        if (pct <= 0.f || !maxHealth)
            return 0;
        double const v = double(maxHealth) * double(pct) / 100.0;
        std::uint32_t const r = static_cast<std::uint32_t>(v + 0.5);
        return r ? r : 1u;
    }

    // From a point `cycleNowMs` in a cycle of `cycleMs`, the wait until `offsetMs` comes round (0: now).
    constexpr std::uint32_t MsToCycleOffset(std::uint32_t cycleNowMs, std::uint32_t offsetMs, std::uint32_t cycleMs)
    {
        if (!cycleMs)
            return 0;
        std::uint32_t const now = cycleNowMs % cycleMs;
        std::uint32_t const at = offsetMs % cycleMs;
        return at >= now ? at - now : cycleMs - now + at;
    }

    // One power's cadence on the owner's fight clock (ms). Armed at `nowMs`: the first is due at now + firstMs; each
    // firing sets the next at now + everyMs (everyMs 0: never again); Delay moves a due power that could not fire (a
    // busy caster, no victim) by retryMs.
    class PowerClock
    {
    public:
        constexpr void Arm(std::uint64_t nowMs, Cadence c)
        {
            _cadence = c;
            _next = nowMs + c.firstMs;
            _armed = true;
        }
        constexpr void Disarm() { _armed = false; }
        constexpr bool Armed() const { return _armed; }
        constexpr bool Due(std::uint64_t nowMs) const { return _armed && nowMs >= _next; }
        constexpr void Fired(std::uint64_t nowMs)
        {
            if (!_cadence.everyMs)
                _armed = false;
            else
                _next = nowMs + _cadence.everyMs;
        }
        constexpr void Delay(std::uint64_t nowMs, std::uint32_t retryMs) { _next = nowMs + retryMs; }
        constexpr std::uint64_t Next() const { return _next; }
        constexpr Cadence const& Of() const { return _cadence; }

    private:
        Cadence _cadence;
        std::uint64_t _next = 0;
        bool _armed = false;
    };
}

#endif
