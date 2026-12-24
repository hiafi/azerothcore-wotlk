/*
 * mod-dungeon-bosses, Molten Core: Gehennas's pure rules and numbers (D3;
 * docs/dungeons/molten-core-gehennas-rework.md, Build spec N1 to N7 and H1 to H4). No engine header:
 * tests/mcore_gehennas_test.cpp includes it as it is.
 *
 * Every clock is in ms since the pull. A beat is due in the step (prev, now] that crosses it (Crossed), so nothing
 * drifts and the whole schedule is one table:
 *
 *   curse     every 6 s, one stack on everyone; Fire burns them off (3 a hit of this fight's own fire, 1 of any other)
 *   volley    every 5 s, 2.5 s off the whole seconds; none in a Drought, more targets in the Gathering dark
 *   Rain      every 10 s; in a Drought every 5 s on 1 per 7 players instead (the Firestorm)
 *   Fists     the two Flamewakers at 4 and 10 of each 12 s, a 3 s windup
 *   Sunder    every 6 s on whoever holds a Flamewaker
 *   heroic    from 1:00 a loop of 60 s: 0 to 20 the Drought, 20 to 50 the rush, 50 to 60 the Gathering dark (and 0:50
 *             to 1:00 before the first Drought)
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_GEHENNAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_GEHENNAS_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace McGehennas
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_GEHENNAS;

    // apps/dbc-tools source/npcs/molten_core/gehennas.py (lib/test_mcore_gehennas.py pins both sides).
    enum GehennasSpells : std::uint32_t
    {
        SPELL_CURSE         = 225080,   // -10% healing received a stack, 10 at most; a Curse
        SPELL_DROUGHT       = 225081,   // heroic: no healing at all, on everyone
        SPELL_CURSE_CAST    = 225082,   // look: he curses the room
        SPELL_BURN_OFF      = 225083,   // look: this fight's fire burns stacks off a player
        SPELL_RAIN          = 225084,   // a tick of the Rain, by the registry
        SPELL_RAIN_CURE     = 225085,   // the same tick on a player who stands in it to burn the curse off
        SPELL_RAIN_LOOK     = 225086,   // look: the fire on the ground, on a stalker
        SPELL_VOLLEY_CAST   = 225087,   // look: he throws the volley
        SPELL_VOLLEY        = 225088,   // one bolt
        SPELL_FIST_BAR      = 225089,   // a Flamewaker's 3 s windup
        SPELL_FIST          = 225090,   // the Fist, by the registry
        SPELL_FIST_CURE     = 225091,   // the same Fist on a player who takes it for the cure
        SPELL_FIST_STUN     = 225092,
        SPELL_SUNDER        = 225093
    };

    constexpr std::uint32_t kStockStrike = 19730;   // the Flamewakers' own (ruling: keep)

    // The spawns of his two Flamewakers (11661): 0 raises its Fist at 4 of each 12 s, 1 at 10.
    constexpr std::array<std::uint32_t, 2> kGuardSpawns{ { 56738, 56739 } };

    enum GehennasTags : std::uint32_t               // drill tags 1650 to 1664
    {
        TAG_RAIN        = 1650,     // Zone: whoever must stay out of a Rain
        TAG_CURE        = 1651,     // Soak: the players at 5 stacks or more, a Rain or a Fist (one claim a bot)
        TAG_FIST        = 1652,     // Zone: whoever must step out of a Fist
        TAG_FIRESTORM   = 1653,     // Zone: a Rain of the Drought; nobody is let in
        TAG_GUARD_PARK  = 1654      // where the off tank holds the Flamewakers
    };

    // creature_text groups of 12259 (rev_gehennas_molten_core.sql).
    enum GehennasTexts : std::uint8_t
    {
        EMOTE_DROUGHT       = 0,
        EMOTE_DROUGHT_ENDS  = 1,
        EMOTE_DARK          = 2
    };

    namespace Tune
    {
        constexpr std::uint32_t kCurseEveryMs = 6000;
        constexpr std::uint32_t kCurseCap = 10;             // a tenth of all healing each: none is left at ten
        constexpr std::uint32_t kCurseHealingPct = 10;
        constexpr std::uint32_t kBurnPerOwnHit = 3;         // a Rain tick or a Fist
        constexpr std::uint32_t kBurnPerOtherHit = 1;       // any other Fire hit (the shared kit's count)
        constexpr std::uint32_t kCureAtStacks = 5;          // the fire is a hazard below, the cure from here on
        constexpr std::uint32_t kOwnHitKeepMs = 1000;       // half a tick, for a slow update: an older note was no hit

        constexpr std::uint32_t kRainEveryMs = 10000;
        constexpr std::uint32_t kRainWarnMs = 2000;
        constexpr std::uint32_t kRainBurnMs = 8000;
        constexpr std::uint32_t kRainTickMs = 2000;
        constexpr float kRainRadiusYd = 10.f;
        constexpr float kFirePct = 20.f;                    // a Rain tick and a Fist
        constexpr float kInspiredPct = 25.f;                // the brand of Koro (brands.py INSPIRE_DAMAGE_PCT)

        constexpr std::uint32_t kVolleyEveryMs = 5000;
        constexpr std::uint32_t kVolleyOffsetMs = 2500;
        constexpr std::uint32_t kVolleyPerPlayers = 5;
        constexpr std::uint32_t kDarkVolleyPerPlayers = 3;
        constexpr float kVolleyPct = 25.f;

        constexpr std::uint32_t kFistEveryMs = 12000;
        constexpr std::array<std::uint32_t, 2> kFistOffsetMs{ { 4000, 10000 } };
        constexpr std::uint32_t kFistWindupMs = 3000;
        constexpr std::uint32_t kFistStunMs = 2000;
        constexpr float kFistRadiusYd = 8.f;

        constexpr std::uint32_t kSunderEveryMs = 6000;
        constexpr std::uint32_t kSunderOffsetMs = 3000;     // never on the curse's beat
        constexpr std::uint32_t kSunderMax = 5;
        constexpr std::uint32_t kSunderMs = 30000;
        constexpr std::uint32_t kSunderArmorPct = 5;        // a stack (HANDOFF section 7 #26)
        constexpr float kSunderReachYd = 10.f;
        constexpr std::uint32_t kStrikeMinMs = 4000;
        constexpr std::uint32_t kStrikeMaxMs = 6000;

        constexpr std::uint32_t kLoopMs = 60000;            // heroic
        constexpr std::uint32_t kDroughtMs = 20000;
        constexpr std::uint32_t kDarkFromMs = 50000;
        constexpr std::uint32_t kStormEveryMs = 5000;
        constexpr std::uint32_t kStormPerPlayers = 7;

        constexpr std::uint32_t kCurePerPlayers = 2;        // bots let into one fire at a time: half the raid
        constexpr std::uint32_t kCureHealthBandPct = 50;    // the healthier half first, then the nearest
        constexpr std::uint32_t kSwapPollMs = 1000;
        constexpr std::uint32_t kSwapWithinMs = 5000;
        constexpr std::uint32_t kParkMs = 20000;
        constexpr std::uint32_t kParkRenewMs = 15000;
        constexpr float kParkRadiusYd = 4.f;

        constexpr std::uint32_t kGuardHealth = 15000;       // a player, each Flamewaker
        constexpr std::uint32_t kGuardHealthHeroic = 20000;
    }

    // The Flamewakers' ground: 13 yd east of him, so a Fist does not cover the melee at his feet and they can still
    // walk into one [navmesh estimate: inside the room's polygon by 7 yd].
    constexpr DungeonKit::Vec2 kGuardSpot{ 911.f, -546.f };
    constexpr float kGuardSpotZ = -203.4f;

    // ----------------------------------------------------------------------------------------------------------------
    // The clock
    // ----------------------------------------------------------------------------------------------------------------

    // The beat (offset + k x every) that lies in (prev, now], the last one if there are several.
    constexpr std::optional<std::uint32_t> Crossed(std::uint32_t prev, std::uint32_t now, std::uint32_t every,
        std::uint32_t offset)
    {
        if (!every || now <= prev || now < offset)
            return std::nullopt;
        std::uint32_t const beat = now - (now - offset) % every;
        return beat > prev ? std::optional<std::uint32_t>(beat) : std::nullopt;
    }

    enum class Phase : std::uint8_t
    {
        Burning,        // the normal fight, and heroic's rush
        Dark,
        Drought
    };

    constexpr Phase PhaseAt(std::uint32_t ms, bool heroic)
    {
        if (!heroic)
            return Phase::Burning;
        std::uint32_t const loop = ms % Tune::kLoopMs;
        if (ms >= Tune::kLoopMs && loop < Tune::kDroughtMs)
            return Phase::Drought;
        return loop >= Tune::kDarkFromMs ? Phase::Dark : Phase::Burning;
    }

    // Nobody is let into a fire that hits in a Drought: it could cure nothing and nobody heals its damage. Asked for
    // the tick, not for the moment of the warning: the Fist raised at 58 of a loop lands at 61.
    constexpr bool CureShut(std::uint32_t hitMs, bool heroic)
    {
        return PhaseAt(hitMs, heroic) == Phase::Drought;
    }

    // What an Inspired unit hits for.
    constexpr float InspiredPct(float pct, bool inspired)
    {
        return inspired ? pct * (1.f + Tune::kInspiredPct / 100.f) : pct;
    }

    constexpr char const* PhaseName(Phase p)
    {
        return p == Phase::Drought ? "drought" : p == Phase::Dark ? "dark" : "burning";
    }

    constexpr std::uint32_t DroughtMsIn(std::uint32_t ms)
    {
        return ms % Tune::kLoopMs;
    }

    // The next moment `phase` begins after `ms` (heroic).
    constexpr std::uint32_t NextPhaseMs(std::uint32_t ms, Phase phase)
    {
        std::uint32_t const at = phase == Phase::Drought ? 0 : phase == Phase::Dark ? Tune::kDarkFromMs
            : Tune::kDroughtMs;
        std::uint32_t next = ms - ms % Tune::kLoopMs + at;
        while (next <= ms || PhaseAt(next, true) != phase)
            next += Tune::kLoopMs;
        return next;
    }

    // The volley's players beside his tank: 0 in a Drought.
    constexpr std::uint32_t VolleyPerPlayers(Phase phase)
    {
        return phase == Phase::Drought ? 0 : phase == Phase::Dark ? Tune::kDarkVolleyPerPlayers
            : Tune::kVolleyPerPlayers;
    }

    struct RainBeat
    {
        std::uint32_t at = 0;
        bool storm = false;         // 1 per kStormPerPlayers, else one
    };

    // The Rain due in (prev, now]. The Firestorm's four waves stand on the Drought's 0, 5, 10 and 15.
    constexpr std::optional<RainBeat> RainDue(std::uint32_t prev, std::uint32_t now, bool heroic)
    {
        if (std::optional<std::uint32_t> const wave = Crossed(prev, now, Tune::kStormEveryMs, Tune::kLoopMs))
            if (PhaseAt(*wave, heroic) == Phase::Drought)
                return RainBeat{ *wave, true };
        if (std::optional<std::uint32_t> const rain = Crossed(prev, now, Tune::kRainEveryMs, Tune::kRainEveryMs))
            if (PhaseAt(*rain, heroic) != Phase::Drought)
                return RainBeat{ *rain, false };
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A burning Rain
    // ----------------------------------------------------------------------------------------------------------------

    // The first tick after `now` of a Rain that lands at `landMs` (nullopt: it is burnt out). Four ticks: at the
    // landing and 2, 4 and 6 s later.
    constexpr std::optional<std::uint32_t> NextRainTick(std::uint32_t landMs, std::uint32_t now)
    {
        if (now < landMs)
            return landMs;
        std::uint32_t const tick = landMs + ((now - landMs) / Tune::kRainTickMs + 1) * Tune::kRainTickMs;
        return tick < landMs + Tune::kRainBurnMs ? std::optional<std::uint32_t>(tick) : std::nullopt;
    }

    constexpr std::uint32_t RainTicks()
    {
        return Tune::kRainBurnMs / Tune::kRainTickMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Burning stacks off
    // ----------------------------------------------------------------------------------------------------------------

    // The kit took one stack for each of `counted` Fire hits; `own` of them were noted as this fight's own fire. What
    // is still owed: two more for each. A noted hit that did no damage (an immune player) was not counted, so no more
    // than `counted` of them are paid.
    constexpr std::uint32_t OwedStacks(std::uint32_t own, std::uint32_t counted)
    {
        return std::min(own, counted) * (Tune::kBurnPerOwnHit - Tune::kBurnPerOtherHit);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The tanks
    // ----------------------------------------------------------------------------------------------------------------

    struct TankView
    {
        std::uint64_t bossTank = 0;                         // raw guids; 0: nobody, or no player
        std::uint32_t bossTankStacks = 0;
        std::array<std::uint64_t, 2> guardTank{ { 0, 0 } }; // 0: that Flamewaker is dead or on nobody
        std::array<std::uint32_t, 2> guardTankStacks{ { 0, 0 } };
        std::uint32_t otherStacks = 0;                      // the most Sunder on a living player who is not bossTank
    };

    enum class Swap : std::uint8_t
    {
        None,
        Guards,         // the other tank takes the Flamewakers of `guards`
        Boss            // the other tank takes Gehennas
    };

    struct SwapPlan
    {
        Swap what = Swap::None;
        std::uint8_t guards = 0;    // bit i: Flamewaker i

        constexpr bool operator==(SwapPlan const& o) const { return what == o.what && guards == o.guards; }
    };

    // Who should hold what (N5). One tank holds him and the other both Flamewakers; at five Sunders they trade, in
    // two steps: first the clean tank takes the Flamewakers, then the sundered one takes him. A tank who holds both
    // without a sundered partner (the pull, a partner raised from the dead) gives the Flamewakers away.
    constexpr SwapPlan DecideSwap(TankView const& v)
    {
        SwapPlan plan;
        if (!v.bossTank)
            return plan;
        std::uint8_t tired = 0;
        std::uint8_t mine = 0;
        for (std::size_t i = 0; i < v.guardTank.size(); ++i)
        {
            if (!v.guardTank[i])
                continue;
            if (v.guardTank[i] == v.bossTank)
                mine |= std::uint8_t(1u << i);
            else if (v.guardTankStacks[i] >= Tune::kSunderMax)
                tired |= std::uint8_t(1u << i);
        }
        // Step one, and its second half when the taker already has one of them (and its first stacks).
        if (tired && (!v.bossTankStacks || (mine && v.bossTankStacks < Tune::kSunderMax)))
            return { Swap::Guards, tired };
        if (!mine || tired)
            return plan;
        if (v.otherStacks >= Tune::kSunderMax)
            return { Swap::Boss, 0 };
        return { Swap::Guards, mine };
    }
}

#endif
