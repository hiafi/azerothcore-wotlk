/*
 * mod-dungeon-bosses, Stormwind Stockade D5: Hamhock (1717), the pure, host-testable half (no engine headers;
 * tests/stockade_hamhock_test.cpp). The spell ids of kSpellsHamhock (216810-216869), the registry tags (the
 * stockade-shapes drill's Hamhock block, BM MechanicDrill.h kStkTag 466-469, WP-G1), the text groups, the tuning
 * (`namespace Tune`, handoff section 3.5 rule 24), and the rules the host test pins: the beats (NextDue, the Chain
 * Lightning cadence under Bloodlust), the volley sizes (normal one guard or a body, heroic two guards plus bodies
 * with a logged technical ceiling), Static's per-player range (s7 #19 A: 8 yd + 1.2 yd a stack; s7 #22 A: a jump uses
 * the larger of the two players' ranges), the chain's jump order, Blood on the Stone's cap, and the landing picks
 * (the gold catch circle 8 to 18 yd from the nearest player with the "farthest from everyone, at least 6 yd" fallback,
 * s7 #19 A; the red bodies clear of the gold ones).
 *
 * Build spec: SP 1174-1388 (HH1-HH6, Build spec 1325), rulings 26-28; handoff section 3.5 D5 digest, rules 1-56 and the
 * kick table, sections 3.6, 3.8, 3.9 row 6, section 7 #19 A, #22 A, #28 A, section 10. The GuardToss hostage trick
 * (HostageTricks.h; HostageTrickToss.cpp) reads its pure rules here too. Health is StockadeRework.h Health: never
 * restated here.
 *
 * No stock code is mirrored: the stock unit ran SmartAI 1717 (dropped by the S0 rev); Chain Lightning 421 and Bloodlust
 * 6742 are re-made as copies in the slice (rule 16: 421 is a live shaman overlay, never edited).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_HAMHOCK_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_HAMHOCK_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "StockadeRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace StockadeHamhock
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using StockadeRework::kSpellsHamhock;
    using StockadeRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (StockadeRework.h; ids.yaml reservation `stormwind_stockade`).
    inline constexpr StockadeRework::IdSlice kSpellSlice = kSpellsHamhock;

    // Declared in apps/dbc-tools source/npcs/stormwind_stockade/hamhock.py (same ids; lib/
    // test_stormwind_stockade_hamhock.py pins each name to its offset).
    enum HamhockSpells : std::uint32_t
    {
        SPELL_TOSS_SCOOP            = kSpellSlice.first + 0,    // HH1 the 1.5 s scoop bar (Physical, InterruptFlags 0)
        SPELL_TOSS_CATCH_HIT        = kSpellSlice.first + 1,    // HH1 the catcher: resolve copy (Physical)
        SPELL_TOSS_DROP_HIT         = kSpellSlice.first + 2,    // HH1 an empty circle, everyone: resolve copy
        SPELL_TOSS_CATCH_LOOK       = kSpellSlice.first + 3,    // HH1 the catch (SV 12200 on the guard)
        SPELL_STONE_SLAM_LOOK       = kSpellSlice.first + 4,    // a guard, a body or the Crush on the stone (SV 8083)
        SPELL_TOSS_BLOOD_LOOK       = kSpellSlice.first + 5,    // HH1 the dropped guard's blood burst (SV 121)
        SPELL_WINDED                = kSpellSlice.first + 6,    // HH1 heroic: the catcher cannot catch for 20 s
        SPELL_BODY_HIT              = kSpellSlice.first + 7,    // HH2 a thrown body: resolve copy (Physical)
        SPELL_BLOOD_ON_THE_STONE    = kSpellSlice.first + 8,    // HH1 group failure: +15% attack speed a stack
        SPELL_CHAIN_LIGHTNING       = kSpellSlice.first + 9,    // HH3 the 2 s cast at a player (InterruptFlags 0)
        SPELL_CHAIN_TARGET_HIT      = kSpellSlice.first + 10,   // HH3 the target: resolve copy (Nature)
        SPELL_CHAIN_JUMP_HIT        = kSpellSlice.first + 11,   // HH3 each jump: resolve copy (Nature)
        SPELL_CHAIN_JUMP_LOOK       = kSpellSlice.first + 12,   // HH3 the jump beam, struck player to the next (SV 36)
        SPELL_STATIC                = kSpellSlice.first + 13,   // HH3 heroic: the stacks on a player (SV 6944)
        SPELL_CRUSH_BAR             = kSpellSlice.first + 14,   // HH4 the 2 s bar (Physical, InterruptFlags 0)
        SPELL_CRUSH_HIT             = kSpellSlice.first + 15,   // HH4 the 5 yd circle: resolve copy (Physical)
        SPELL_BLOODLUST             = kSpellSlice.first + 16,   // HH5 his own copy: +30% attack speed, 20 s, Magic
        SPELL_CHARGE_LOOK           = kSpellSlice.first + 17,   // PT1 his charge to a guard (Charge 100's SV 867)
        // kSpellSlice.first + 18 .. kSpellSlice.last (216828-216869): spare
    };
    std::uint32_t constexpr kSpellCount = 18;
    static_assert(kSpellSlice.Contains(SPELL_TOSS_SCOOP) && kSpellSlice.Contains(SPELL_CHARGE_LOOK),
        "Hamhock's spells sit in the slice");

    // Registry tags: the stockade-shapes drill's Hamhock block (BM MechanicDrill.h kStkTag 466-469, WP-G1; change both
    // together). 480-483 are this fight's own (not drilled; outside the drill block 450-475).
    enum HamhockTags : std::uint32_t
    {
        TAG_CATCH           = 466,  // HH1: the gold 1-body Soak (a thrown guard nobody caught posts MissedSoak here)
        TAG_BODY            = 467,  // HH1 heroic / HH2: a body's red circle
        TAG_SPREAD          = 468,  // HH3: the persistent 8 yd Spread and the jumps' hits (normal)
        TAG_SPREAD_STATIC   = 469,  // HH3 heroic: the per-player Spread (8 + 1.2 a Static stack) and the jumps' hits
        TAG_DROP            = 480,  // HH1: a dropped guard, everyone
        TAG_CATCH_HIT       = 481,  // HH1: the catcher's hit
        TAG_CHAIN_TARGET    = 482,  // HH3: the lightning's target
        TAG_CRUSH           = 483,  // HH4: the Crush
    };

    // The tag table the drill shares (lib/test_stormwind_stockade_hamhock.py diffs it against MechanicDrill.h when
    // BM_SRC is set).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 4> kDrillTags{ {
        { TAG_CATCH, "kStkTagCatch" },
        { TAG_BODY, "kStkTagBody" },
        { TAG_SPREAD, "kStkTagStatic" },
        { TAG_SPREAD_STATIC, "kStkTagStaticStacks" },
    } };

    // Texts (creature_text 1717; rule 33: group 0 is the stock aggro yell "I'll crush you!", kept; SP's lines 1-5 are
    // new rows in rev_hamhock_stormwind_stockade.sql).
    enum HamhockTexts : std::uint8_t
    {
        SAY_CRUSH           = 0,    // stock yell: the aggro and HH4
        EMOTE_TOSS          = 1,    // "%s charges a guard and hurls him!" (41, PT1: user 2026-12-18)
        EMOTE_CHAIN         = 2,    // "%s calls lightning down on $n!" (41)
        EMOTE_BLOODLUST     = 3,    // "%s roars with bloodlust!" (41)
        SAY_SPLAT           = 4,    // "Hah! Little man go splat!" (yell): a dropped guard
        SAY_THROW_ALL       = 5,    // "Me throw ALL of them!" (yell): heroic, the third volley
    };

    // The guard's two lines (SP lines 6 and 7) live on the shared Captured Stockade Guard 301520. The orchestrator's
    // band ruling (2026-12-06): each boss owns its own groups there (Targorr 10-19, Dextren 20-29, Kam 30-39, Hamhock
    // 40-49), so one rev never deletes another's.
    std::uint8_t constexpr kGuardTextBandFirst = 40;
    std::uint8_t constexpr kGuardTextBandLast = 49;
    enum GuardTexts : std::uint8_t
    {
        SAY_GUARD_IN_AIR    = 40,   // SP line 6: "Catch me! Somebody catch me!" (yell)
        SAY_GUARD_CAUGHT    = 41,   // SP line 7: "Never again. Never." (say)
    };

    // `.dbtest stockade hamhock <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum HamhockActions : std::int32_t
    {
        ACTION_TEST_TOSS        = 1,
        ACTION_TEST_CHAIN       = 2,
        ACTION_TEST_CRUSH       = 3,
        ACTION_TEST_BLOODLUST   = 4,
        ACTION_TEST_STATIC      = 5,    // heroic: +5 Static on every player
        ACTION_TEST_BODY        = 6,    // one body at a random player (the HH2 shape on either difficulty)
    };

    enum HamhockData : std::uint32_t
    {
        DATA_TEST_ENGAGED   = 1,
        DATA_TEST_VOLLEYS   = 2,
        DATA_TEST_DROPPED   = 3,
        DATA_TEST_CAUGHT    = 4,
        DATA_TEST_CHAINS    = 5,
    };

    // MovePoint id of a caught guard's walk back to the pile (the toss trick).
    std::uint32_t constexpr kPointWalkBack = 0x48480001;
    // MoveCharge id of his charge to a guard (PT1).
    std::uint32_t constexpr kPointChargeGuard = 0x48480002;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SP Build spec 1325-1388, "Tuning starting points"; rulings 26-28; s7 #19 A, #22 A, #28 A; rule 24)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // HH1 Guard Toss: the emote (line 1), a 1.5 s scoop bar, then the guard is in the air 3.5 s to a 3 yd gold
        // circle (a registry Soak of 1 body) 8 to 18 yd from the nearest player (s7 #19 A), falling back to the floor
        // point farthest from everyone when none fits (at least 6 yd). Normal: one guard, first at 10 s, then every
        // 15 s. Heroic: two guards every 12 s from 10 s ("with fewer than two alive, the ones that are"). The catcher
        // takes 20% / 25% (Physical, no Weakened: a done job); heroic Winded 20 s and the catch clears their Static.
        // An empty circle: the guard dies on the stone, 15% / 30% to everyone and a stack of Blood on the Stone.
        inline constexpr NH<std::uint32_t> kTossFirstMs{ 10000, 10000 };
        inline constexpr NH<std::uint32_t> kTossEveryMs{ 15000, 12000 };
        std::uint32_t constexpr kScoopMs = 1500;
        static_assert(kScoopMs >= kWarningFloorMs, "the scoop meets the warning floor");
        std::uint32_t constexpr kFlightMs = 3500;
        static_assert(kFlightMs >= kWarningFloorMs, "the flight meets the warning floor");
        float constexpr kCatchRadiusYd = 3.f;
        inline constexpr NH<float> kCatchPct{ 20.f, 25.f };
        inline constexpr NH<float> kDropAllPct{ 15.f, 30.f };
        float constexpr kLandMinYd = 8.f;           // s7 #19 A (the spec's 10 had no fit in 7% of layouts)
        float constexpr kLandMaxYd = 18.f;
        float constexpr kLandFallbackMinYd = 6.f;
        inline constexpr NH<std::uint32_t> kGuardsPerVolley{ 1, 2 };
        // Unruled (rule 24, a named switch): two gold circles in one volley land at least this far apart, so their
        // two catchers stand clear of the 8 yd jump range.
        float constexpr kGoldApartYd = 12.f;
        std::uint32_t constexpr kWindedMs = 20000;
        // The landing grid: a candidate every 1.5 yd whose whole circle (plus the margin) is on the room's floor.
        float constexpr kLandingGridYd = 1.5f;
        float constexpr kLandingWallMarginYd = 0.5f;
        float constexpr kLandingFloorZTolYd = 2.5f;     // the floor under a candidate within this of the owner's z
        // The arc of the throw (the flight's time is kFlightMs whatever its height): about 6 yd high. The kit's JumpTo
        // would lift a 3.5 s arc about 30 yd into the hall's roof, so the toss calls MoveJump with this height.
        float constexpr kTossArcHeightYd = 6.f;
        // The toss trick's walk back (GuardTossSpec::walkBackToPile): arrived within 1 yd (then bound again); a walk
        // that does not end in 15 s is finished by a teleport. Hamhock no longer sets it (PT1: a caught guard stays
        // where he was caught).
        float constexpr kWalkBackArriveYd = 1.f;
        std::uint32_t constexpr kWalkBackTimeoutMs = 15000;
        // The registry's Soak resolves at the flight's end; with no resolve this long after it, the toss judges the
        // circle by distance itself (a refused registration).
        std::uint32_t constexpr kResolveGraceMs = 750;
        // PT1 (user 2026-12-18): a volley's guards are handled one after another. He charges to the guard (Charge
        // 100's look), stops kChargeStandOffYd short of him, casts the scoop bar there and throws, then the next guard
        // (heroic two), then he goes back to his victim (threat and victim unchanged). A charge that has not arrived
        // by its travel time plus kChargeGraceMs throws from where he stands (logged). A scoop that never reports its
        // flight is let go after kScoopWaitMs. Chain Lightning and the Crush wait from the first charge until the last
        // guard of the volley is thrown, then may fire at once (he need not be back on the tank).
        float constexpr kChargeSpeedYd = 24.f;      // yd/s: across the 33 yd hall in under 1.5 s (Bruegal's lunge: 30)
        float constexpr kChargeStandOffYd = 2.f;
        float constexpr kChargeArriveYd = 1.5f;
        std::uint32_t constexpr kChargeGraceMs = 1000;
        std::uint32_t constexpr kScoopWaitMs = kScoopMs + 1000;

        // HH2 bodies. Normal: once no live guard is on the pile and one is dead, a dead guard is thrown in place of a
        // live one: an 8 yd red circle at a random player's spot, 40% and Weakened. Heroic: dead inmates with every
        // volley (none in the first, then one more a volley, no cap), 6 yd red circles clear of the gold ones, 60%,
        // no Weakened (s7 #28 A: many-source bodies). The same 3.5 s flight.
        inline constexpr NH<float> kBodyRadiusYd{ 8.f, 6.f };
        inline constexpr NH<float> kBodyPct{ 40.f, 60.f };
        inline constexpr NH<bool> kBodyWeakened{ true, false };
        std::uint32_t constexpr kBodiesFirstVolley = 0;
        std::uint32_t constexpr kBodiesPerVolley = 1;
        // Rule 48: no design cap on heroic; a technical ceiling, logged once when reached. Twelve 6 yd circles are
        // 1,357 sq yd, 177% of the 767 sq yd hall (the seventh volley's six already cover nearly all of it).
        std::uint32_t constexpr kBodiesCeiling = 12;
        float constexpr kBodyGoldGapYd = 1.f;       // a red rim at least this far from a gold rim
        float constexpr kBodyNearGoldYd = 5.f;      // "near them": the extra bodies prefer this close past the gap
        std::uint32_t constexpr kBodyLingerMs = 1500;   // the prop lies there this long after landing, then goes

        // Blood on the Stone: +15% attack speed a stack for the rest of the fight, capped by the three guards.
        std::uint32_t constexpr kBloodStonePctPerStack = 15;
        std::uint32_t constexpr kBloodStoneCap = 3;

        // HH3 Chain Lightning: a 2 s Nature cast (InterruptFlags 0: bots' kicks do nothing) at a random player, tank
        // included, named in the emote. The target takes 20% / 30% Nature whatever they do; it jumps to every player
        // within the jump range of a struck one, 30% / 50% and Weakened each. First at 5 s, then every 10 s, every
        // 6 s under Bloodlust. Heroic: every cast leaves a Static stack on every player; a jump between two players
        // uses the larger of their ranges (s7 #22 A), each 8 yd + 1.2 yd a stack (s7 #19 A).
        std::uint32_t constexpr kChainFirstMs = 5000;
        std::uint32_t constexpr kChainEveryMs = 10000;
        std::uint32_t constexpr kChainLustEveryMs = 6000;
        std::uint32_t constexpr kChainCastMs = 2000;
        static_assert(kChainCastMs >= kWarningFloorMs, "Chain Lightning meets the warning floor");
        inline constexpr NH<float> kChainTargetPct{ 20.f, 30.f };
        inline constexpr NH<float> kChainJumpPct{ 30.f, 50.f };
        float constexpr kChainJumpYd = 8.f;
        float constexpr kStaticPerStackYd = 1.2f;
        // Rule 48 (BM-S Q2: D5's): no design cap; a technical ceiling at 25 stacks (38 yd), past the hall's 33 yd
        // diameter, where every player already reaches every other. Logged once when reached.
        std::uint32_t constexpr kStaticCeiling = 25;
        float constexpr kStaticMaxYd = kChainJumpYd + kStaticPerStackYd * float(kStaticCeiling);
        std::uint32_t constexpr kStaticStacksPerCast = 1;
        // The Spread lives the whole fight (it is re-registered if it ever lapses).
        std::uint32_t constexpr kSpreadMs = 1200000;
        std::uint32_t constexpr kSpreadTickMs = 500;

        // HH4 "I'll crush you!": the yell (group 0), a 2 s Physical bar, a 5 yd circle on the tank's spot, 40% / 60%
        // and Weakened (the tank row on the tank). First at 15 s, then every 20 s. Heroic: the circle follows the tank
        // for the first 1 s of the wind-up.
        std::uint32_t constexpr kCrushFirstMs = 15000;
        std::uint32_t constexpr kCrushEveryMs = 20000;
        std::uint32_t constexpr kCrushCastMs = 2000;
        static_assert(kCrushCastMs >= kWarningFloorMs, "Crush meets the warning floor");
        float constexpr kCrushRadiusYd = 5.f;
        inline constexpr NH<float> kCrushPct{ 40.f, 60.f };
        inline constexpr NH<std::uint32_t> kCrushFollowMs{ 0, 1000 };
        static_assert(kCrushCastMs - kCrushFollowMs.heroic >= 1000, "the heroic Crush shows its last spot for 1 s");
        std::uint32_t constexpr kSlamStalkerMs = 2500;

        // HH5 Bloodlust: his own copy (6742 is never edited), on himself only, 20 s every 40 s from 20 s, +30% attack
        // speed, Magic (a purge or an offensive dispel strips it: a reward), and Chain Lightning every 6 s while up.
        std::uint32_t constexpr kLustFirstMs = 20000;
        std::uint32_t constexpr kLustEveryMs = 40000;
        std::uint32_t constexpr kLustMs = 20000;
        std::uint32_t constexpr kLustHastePct = 30;
        std::uint32_t constexpr kLustPurgePriority = 1;

        std::uint32_t constexpr kBarRetryMs = 1000;     // a refused bar is retried (rule 15)
        std::uint32_t constexpr kReassertMs = 1000;     // rule 25
        std::uint32_t constexpr kAuraStackLimit = 255;  // the client's counter
        std::uint32_t constexpr kHeroicShoutVolley = 2; // 0-based: the third volley ("Me throw ALL of them!")
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Beats (RB-17: no beat starves another)
    // ----------------------------------------------------------------------------------------------------------------

    // The next due time of a beat that fired at `now` and was due at `due`: one period on, but never sooner than half
    // a period from now (a late beat does not fire twice in a row).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    constexpr std::uint32_t ChainEveryMs(bool bloodlust)
    {
        return bloodlust ? Tune::kChainLustEveryMs : Tune::kChainEveryMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Volleys
    // ----------------------------------------------------------------------------------------------------------------

    // The live guards one volley throws: at most one (normal) or two (heroic) of the free ones. PT1 (user 2026-12-18):
    // a caught guard stays where he was caught, so a free guard is any living one not scooped or in the air, on the
    // pile or wherever he landed.
    constexpr std::uint32_t GuardsThisVolley(bool heroic, std::uint32_t free)
    {
        return std::min(free, Tune::kGuardsPerVolley(heroic));
    }

    // Heroic: the dead inmates of volley `volley` (0-based): none in the first, then one more each, up to the
    // technical ceiling (rule 48; `ceilingHit` tells the caller to log it). Normal: none (its bodies are dead guards,
    // NormalVolleyKind).
    constexpr std::uint32_t BodiesThisVolley(bool heroic, std::uint32_t volley, bool* ceilingHit = nullptr)
    {
        if (ceilingHit)
            *ceilingHit = false;
        if (!heroic)
            return 0;
        std::uint64_t const wanted = std::uint64_t(Tune::kBodiesFirstVolley)
            + std::uint64_t(Tune::kBodiesPerVolley) * volley;
        if (wanted >= Tune::kBodiesCeiling)
        {
            if (ceilingHit)
                *ceilingHit = true;
            return Tune::kBodiesCeiling;
        }
        return std::uint32_t(wanted);
    }

    // Normal: a free live guard when one is there (GuardsThisVolley); else a dead guard's body when one is dead (HH2).
    // PT1: no guard walks back any more, so nothing waits on a walk; None is only the technical case of every living
    // guard still in the air with none dead (the volley is retried in a second).
    enum class NormalVolley : std::uint8_t
    {
        Guard,
        Body,
        None,
    };

    constexpr NormalVolley NormalVolleyKind(std::uint32_t free, std::uint32_t dead)
    {
        if (free > 0)
            return NormalVolley::Guard;
        return dead > 0 ? NormalVolley::Body : NormalVolley::None;
    }

    // PT1: where his charge to a guard stops: `standOffYd` short of the guard on the line from where he stands (where
    // he stands when he is that close already).
    inline Vec2 ChargeStop(Vec2 from, Vec2 guard, float standOffYd)
    {
        float const d = DungeonKit::Distance(from, guard);
        if (d <= standOffYd)
            return from;
        float const k = (d - standOffYd) / d;
        return { from.x + (guard.x - from.x) * k, from.y + (guard.y - from.y) * k };
    }

    // PT1: a charge of `yd` that has not arrived after this long throws from where he stands.
    constexpr std::uint32_t ChargeTimeoutMs(float yd)
    {
        return static_cast<std::uint32_t>(std::max(0.f, yd) / Tune::kChargeSpeedYd * 1000.f) + Tune::kChargeGraceMs;
    }

    // Blood on the Stone: one stack per dropped guard, capped by the three guards.
    constexpr std::uint32_t BloodStoneStacks(std::uint32_t dropped)
    {
        return std::min(dropped, Tune::kBloodStoneCap);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Static and the jumps (s7 #19 A, #22 A; BM-S SpreadRange is the registry's form of the same rule)
    // ----------------------------------------------------------------------------------------------------------------

    // A player's jump range: 8 yd, plus 1.2 yd a Static stack up to the technical ceiling.
    constexpr float StaticRadius(std::uint32_t stacks)
    {
        return Tune::kChainJumpYd + Tune::kStaticPerStackYd * float(std::min(stacks, Tune::kStaticCeiling));
    }

    // A jump between two players: the larger of their ranges, never the sum (s7 #22 A).
    constexpr float PairRange(float aYd, float bYd)
    {
        return std::max(aYd, bYd);
    }

    constexpr bool Reaches(float distYd, float aYd, float bYd)
    {
        return distYd <= PairRange(aYd, bYd);
    }

    // The players the bolt strikes, in order: the target (index `target`), then breadth first every unstruck player a
    // struck one reaches (`reaches(i, j)`), lowest index first within a round. A player is struck once.
    template <class Reach>
    std::vector<std::size_t> ChainOrder(std::size_t count, std::size_t target, Reach&& reaches)
    {
        std::vector<std::size_t> order;
        if (target >= count)
            return order;
        std::vector<bool> struck(count, false);
        order.push_back(target);
        struck[target] = true;
        for (std::size_t head = 0; head < order.size(); ++head)
        {
            std::size_t const from = order[head];
            for (std::size_t j = 0; j < count; ++j)
            {
                if (struck[j] || !reaches(from, j))
                    continue;
                struck[j] = true;
                order.push_back(j);
            }
        }
        return order;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Landings
    // ----------------------------------------------------------------------------------------------------------------

    // A whole circle of radius `r` around `p` on the arena's floor plane: the center and eight rim points inside a
    // region whose z band holds `z`.
    inline bool CircleInArena(Arena const& arena, Vec2 p, float r, float z)
    {
        if (!arena.Contains(p, z))
            return false;
        for (int i = 0; i < 8; ++i)
        {
            float const a = float(i) * 0.785398163f;
            if (!arena.Contains({ p.x + r * std::cos(a), p.y + r * std::sin(a) }, z))
                return false;
        }
        return true;
    }

    // The arena's plane bounds (polygons, circles and frame boxes).
    struct PlaneBox
    {
        float minX = 0.f;
        float minY = 0.f;
        float maxX = 0.f;
        float maxY = 0.f;
        bool valid = false;
    };

    inline PlaneBox BoundsOfArena(Arena const& arena)
    {
        PlaneBox box;
        auto add = [&box](Vec2 p)
        {
            if (!box.valid)
            {
                box = { p.x, p.y, p.x, p.y, true };
                return;
            }
            box.minX = std::min(box.minX, p.x);
            box.minY = std::min(box.minY, p.y);
            box.maxX = std::max(box.maxX, p.x);
            box.maxY = std::max(box.maxY, p.y);
        };
        for (ArenaRegion const& r : arena.regions)
        {
            switch (r.kind)
            {
                case ArenaRegion::Kind::Polygon:
                    for (Vec2 const& p : r.polygon)
                        add(p);
                    break;
                case ArenaRegion::Kind::Circle:
                    add({ r.center.x - r.radius, r.center.y - r.radius });
                    add({ r.center.x + r.radius, r.center.y + r.radius });
                    break;
                case ArenaRegion::Kind::FrameBox:
                    add(DungeonKit::FramePoint(r.frame, r.frameBox.minX, r.frameBox.minY));
                    add(DungeonKit::FramePoint(r.frame, r.frameBox.maxX, r.frameBox.minY));
                    add(DungeonKit::FramePoint(r.frame, r.frameBox.maxX, r.frameBox.maxY));
                    add(DungeonKit::FramePoint(r.frame, r.frameBox.minX, r.frameBox.maxY));
                    break;
            }
        }
        return box;
    }

    // The landing candidates: a grid every `stepYd` whose circle of `circleYd` (plus the wall margin) sits on the
    // arena at height `z`. The engine half drops the ones with no floor under them (rule 51) or inside a prop (rule
    // 50).
    inline std::vector<Vec2> LandingGrid(Arena const& arena, float z, float circleYd,
        float stepYd = Tune::kLandingGridYd)
    {
        std::vector<Vec2> out;
        PlaneBox const box = BoundsOfArena(arena);
        if (!box.valid || stepYd <= 0.f)
            return out;
        float const r = circleYd + Tune::kLandingWallMarginYd;
        for (float x = box.minX; x <= box.maxX; x += stepYd)
            for (float y = box.minY; y <= box.maxY; y += stepYd)
                if (CircleInArena(arena, { x, y }, r, z))
                    out.push_back({ x, y });
        return out;
    }

    inline float NearestDistance(Vec2 p, std::vector<Vec2> const& others)
    {
        float best = std::numeric_limits<float>::infinity();
        for (Vec2 const& o : others)
            best = std::min(best, DungeonKit::Distance(p, o));
        return best;
    }

    // A point a new landing must keep `apartYd` from (another gold circle's center, a body's).
    struct KeepApart
    {
        Vec2 at;
        float apartYd = 0.f;
    };

    inline bool ClearOf(Vec2 p, std::vector<KeepApart> const& keep)
    {
        for (KeepApart const& k : keep)
            if (DungeonKit::Distance(p, k.at) < k.apartYd)
                return false;
        return true;
    }

    struct LandingRule
    {
        float minYd = Tune::kLandMinYd;
        float maxYd = Tune::kLandMaxYd;
        float fallbackMinYd = Tune::kLandFallbackMinYd;
    };

    struct LandingPick
    {
        std::size_t index = 0;
        bool fallback = false;
        float nearestYd = 0.f;
    };

    // s7 #19 A: a random candidate 8 to 18 yd from the nearest player and clear of `keep`; none: the candidate clear of
    // `keep` farthest from everyone, if that is at least 6 yd; else nothing. No players: any candidate clear of `keep`.
    // `rand(n)` returns [0, n).
    template <class Rand>
    std::optional<LandingPick> PickLanding(std::vector<Vec2> const& candidates, std::vector<Vec2> const& players,
        std::vector<KeepApart> const& keep, LandingRule const& rule, Rand&& rand)
    {
        std::vector<std::size_t> pool;
        std::optional<std::size_t> farthest;
        float farthestYd = -1.f;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            if (!ClearOf(candidates[i], keep))
                continue;
            float const d = NearestDistance(candidates[i], players);
            if (players.empty() || (d >= rule.minYd && d <= rule.maxYd))
                pool.push_back(i);
            if (d > farthestYd)
            {
                farthestYd = d;
                farthest = i;
            }
        }
        if (!pool.empty())
        {
            std::size_t const i = pool[rand(pool.size())];
            return LandingPick{ i, false, NearestDistance(candidates[i], players) };
        }
        if (farthest && farthestYd >= rule.fallbackMinYd)
            return LandingPick{ *farthest, true, farthestYd };
        return std::nullopt;
    }

    // HH2 (R-1-B m-3, rule 51): a body aimed at a player off the landing grid (the hall's rim inside the wall margin,
    // a spot with no floor near his height) lands on the grid point nearest him instead. An aim within `tolYd` of a
    // candidate stands (the grid's step covers every floor point inside it); with no candidates the aim stands.
    inline Vec2 SnapToCandidates(Vec2 aim, std::vector<Vec2> const& candidates, float tolYd = Tune::kLandingGridYd)
    {
        Vec2 best = aim;
        float bestYd = std::numeric_limits<float>::infinity();
        for (Vec2 const& c : candidates)
        {
            float const d = DungeonKit::Distance(c, aim);
            if (d < bestYd)
            {
                bestYd = d;
                best = c;
            }
        }
        return bestYd <= tolYd ? aim : best;
    }

    // Where the bodies of one volley land. `aims` are the players to aim at in order (the caller puts the unmarked
    // ones first, rule 46): body i < aims.size() lands on aims[i], or on the candidate nearest it when that spot is
    // inside a gold circle's keep (a red rim at least kBodyGoldGapYd from a gold rim); the rest land on random
    // candidates clear of the golds, preferring ones within kBodyNearGoldYd past that keep of a gold ("near them") and
    // ones not under an earlier body. Fewer spots than `count` when nothing is clear.
    template <class Rand>
    std::vector<Vec2> PickBodySpots(std::vector<Vec2> const& candidates, std::vector<Vec2> const& aims,
        std::vector<Vec2> const& golds, std::uint32_t count, float bodyYd, float goldYd, Rand&& rand)
    {
        std::vector<Vec2> spots;
        float const keepYd = goldYd + bodyYd + Tune::kBodyGoldGapYd;
        std::vector<KeepApart> keep;
        for (Vec2 const& g : golds)
            keep.push_back({ g, keepYd });
        auto nearGold = [&golds, keepYd](Vec2 p)
        {
            for (Vec2 const& g : golds)
                if (DungeonKit::Distance(p, g) <= keepYd + Tune::kBodyNearGoldYd)
                    return true;
            return false;
        };
        for (std::uint32_t i = 0; i < count; ++i)
        {
            if (i < aims.size())
            {
                if (ClearOf(aims[i], keep))
                {
                    spots.push_back(aims[i]);
                    continue;
                }
                std::optional<std::size_t> best;
                float bestYd = std::numeric_limits<float>::infinity();
                for (std::size_t c = 0; c < candidates.size(); ++c)
                {
                    if (!ClearOf(candidates[c], keep))
                        continue;
                    float const d = DungeonKit::Distance(candidates[c], aims[i]);
                    if (d < bestYd)
                    {
                        bestYd = d;
                        best = c;
                    }
                }
                if (!best)
                    break;
                spots.push_back(candidates[*best]);
                continue;
            }
            // Ranked pools: near a gold and not under an earlier body; near a gold; anywhere clear of the golds.
            std::array<std::vector<std::size_t>, 3> pools;
            for (std::size_t c = 0; c < candidates.size(); ++c)
            {
                if (!ClearOf(candidates[c], keep))
                    continue;
                bool const fresh = NearestDistance(candidates[c], spots) >= bodyYd;
                bool const near = golds.empty() || nearGold(candidates[c]);
                if (near && fresh)
                    pools[0].push_back(c);
                if (near)
                    pools[1].push_back(c);
                pools[2].push_back(c);
            }
            std::vector<std::size_t> const* pool = nullptr;
            for (auto const& p : pools)
            {
                if (!p.empty())
                {
                    pool = &p;
                    break;
                }
            }
            if (!pool)
                break;
            spots.push_back(candidates[(*pool)[rand(pool->size())]]);
        }
        return spots;
    }
}

#endif
