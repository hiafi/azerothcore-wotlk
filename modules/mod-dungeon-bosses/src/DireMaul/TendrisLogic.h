/*
 * mod-dungeon-bosses, Dire Maul D5: Tendris Warpwood (11489), pure half (no engine headers;
 * tests/dire_maul_tendris_test.cpp). Build spec docs/dungeons/dire-maul-2-west.md "Tendris Warpwood" (TW1-TW7, Build
 * spec 174-227), hub rulings 35-39, 113-114; handoff section 3.5 D5 digest, 3.6 (numbers), 3.8 (his hall, NAVMESH
 * West 1), section 7 #11 (his formation removed) and section 10 (every section 7 recommendation taken).
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsTendris; apps/dbc-tools
 * source/npcs/dire_maul/tendris_warpwood.py declares the same ids), his creatures (301655-301657), his text groups, the
 * drill tags G1-W's row 5 reads, every percent and timer (`namespace Tune`, rule 24), the beat clock (rule 11, RB-17),
 * his hall (the leash polygon with the ramp's notch cut out, the planter boxes), the bed rules (TW1: a center 15 to 25
 * yd from him with the whole bed on floor, the heroic growth and its technical ceilings), the Sapling spots and growth,
 * the Trample's reach (TW2), the Grasping Vines cadence (TW3: before every second Trample), the Entangle pull spot
 * (TW4) and the heroic seed spot (TW5: 15 yd outward from each Sapling a Trample kills).
 *
 * Frame: WoW's map axes (+x north, +y west); NAVMESH West 1 ("west_tendris.out" and a 4 yd strip scan of the same
 * flood, 2026-12-07, for the notch).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_TENDRIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_TENDRIS_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace DireMaulTendris
{
    using DireMaulRework::kSpellsTendris;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217600-217612; tendris_warpwood.py). 217613-217659 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum TendrisSpells : std::uint32_t
    {
        SPELL_TRAMPLE_CAST      = kSpellsTendris.first + 0,     // TW2 his 3 s bar (Physical, must land)
        SPELL_TRAMPLE_HIT       = kSpellsTendris.first + 1,     // TW2 the 12 yd circle's hit (resolve copy, Physical)
        SPELL_TRAMPLE_LOOK      = kSpellsTendris.first + 2,     // TW2 / TW6 the stomp ring (SV 8083) as it lands
        SPELL_VINES_CAST        = kSpellsTendris.first + 3,     // TW3 the 2 s bar (Nature, kickable)
        SPELL_VINES_HIT         = kSpellsTendris.first + 4,     // TW3 the 15 yd hit (resolve copy, Nature)
        SPELL_VINES_ROOT        = kSpellsTendris.first + 5,     // TW3 the 3 s root (ruling 37; SV 838)
        SPELL_ENTANGLE_HIT      = kSpellsTendris.first + 6,     // TW4 the eruption's hit (resolve copy, Nature, SV 38)
        SPELL_BED_LOOK          = kSpellsTendris.first + 7,     // TW1 a Sapling breaking out or hardening (SV 90344)
        SPELL_SAPLING_GROWTH    = kSpellsTendris.first + 8,     // TW1 the growth clock on a Sapling (DUMMY, a timer)
        SPELL_SAPLING_BARK      = kSpellsTendris.first + 9,     // heroic: Saplings take 90% less damage (No Other Tool)
        SPELL_PROT_TRAMPLE_CAST = kSpellsTendris.first + 10,    // TW6 the Protector's 2 s bar (Physical)
        SPELL_PROT_TRAMPLE_HIT  = kSpellsTendris.first + 11,    // TW6 the 8 yd circle's hit (resolve copy, Physical)
        SPELL_SEED_BURST        = kSpellsTendris.first + 12,    // TW5 heroic: a stamped seed bursts (resolve copy)
    };
    std::uint32_t constexpr kSpellsUsed = 13;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (handoff section 3.3: 301655-301664 are D5's). 301658-301664 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum TendrisCreatures : std::uint32_t
    {
        NPC_SAPLING     = 301655,   // TW1 Warpwood Sapling: 3,000 / 5,000, rooted, harmless (CDI 9590 grown by scale)
        NPC_PROTECTOR   = 301656,   // TW1 / TW6 the fight's Ironbark Protector (25,000 / 45,000, CDI 13489; not 11459)
        NPC_SEED        = 301657,   // TW5 heroic Windblown Seed: a kit helper under the one-seat Soak (a sprout look)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; group 0 is his stock aggro yell, kept)
    // ----------------------------------------------------------------------------------------------------------------
    enum TendrisTexts : std::uint8_t
    {
        YELL_AGGRO      = 0,    // stock: "You do not belong here! Ancients, rise up against these intruders!"
        EMOTE_BED       = 1,    // "The garden floor splits as saplings push through." (TW1, type 41)
        EMOTE_GROWS     = 2,    // "A sapling hardens into an Ironbark Protector!" (type 41)
        YELL_VINES      = 3,    // "Hold them, roots of the garden!" (TW3)
        YELL_DEATH      = 4,    // "The gardens... who will tend them now..."
    };

    // The drill tags of G1-W's `dire-maul-west-shapes` row 5 (handoff section 3.9; G1-E's report: West and North start
    // at 510, so D5 takes 510-516; mod-boss-mechanics src/MechanicDrill.h names them after G1-W reports).
    std::uint32_t constexpr kTagBedPark = 510;      // the tank's Park circle on the newest bed (6 yd, until a Trample)
    std::uint32_t constexpr kTagTrample = 511;      // TW2 the 12 yd circle on him (the tank included)
    std::uint32_t constexpr kTagEntangle = 512;     // TW4 a 4 yd eruption under a player
    std::uint32_t constexpr kTagProtTrample = 513;  // TW6 the Protector's 8 yd circle
    std::uint32_t constexpr kTagSeed = 514;         // TW5 heroic: a one-seat 2 s dwell Soak, the tank excluded
    std::uint32_t constexpr kTagVines = 515;        // TW3 the landed Vines' hit (live only: a registry hit)
    std::uint32_t constexpr kTagBedMarker = 516;    // TW1 the bed's 2 s marker (live only: a decoy circle)

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Section 3.6 (the spec's health; the heroic body is WP-H's template, the adds' set by script).
        inline constexpr NH<std::uint32_t> kBossHealth{ 180000, 300000 };
        // The Sapling: R1 B (normal was 5,000): bots (about 700 add DPS per three DPS) clear a normal bed of three in
        // 12.9 s of its 15 s growth (about 16% to spare). Heroic keeps 5,000 (90% less by hand: his Trample's bed).
        inline constexpr NH<std::uint32_t> kSaplingHealth{ 3000, 5000 };
        inline constexpr NH<std::uint32_t> kProtectorHealth{ 25000, 45000 };

        // TW1 Ancients, Rise
        std::uint32_t constexpr kBedFirstMs = 0;                // the pull (the aggro yell calls the first bed)
        // Normal's own bed timer. Heroic has none: R19 B (user 2026-12-08, CLEAR1) lays each heroic bed as a Trample
        // lands (BedFollowsTrample), so the tank has a whole Trample cycle to park him on it (was every 15 s).
        std::uint32_t constexpr kBedEveryMs = 20000;
        std::uint32_t constexpr kBedMarkerMs = 2000;            // the marker, then the Saplings break out
        std::uint32_t constexpr kBedSaplings = 3;               // normal; heroic one more each bed
        float constexpr kBedRadiusYd = 6.f;                     // normal; heroic 1.5 yd wider each bed, to the cap
        float constexpr kBedGrowthYd = 1.5f;
        // R23 A (user 2026-12-09, CLEAR3): the heroic bed stays at 6 yd, so a Trample landing anywhere in the 6 yd
        // tank spot still covers it (6 + 6 = 12 yd); the Sapling count keeps growing. R21 A's 10.5 yd cap (was a 20
        // yd ceiling) lost edge Saplings to off-center landings.
        float constexpr kBedRadiusCapYd = 6.f;
        float constexpr kBedRingMinYd = 15.f;                   // the bed's center from him
        float constexpr kBedRingMaxYd = 25.f;
        inline constexpr NH<std::uint32_t> kGrowMs{ 15000, 12000 };
        float constexpr kSaplingScaleFrom = 0.4f;               // VR: the Ent at x1 is 3.3 yd tall; "sapling" at x0.4
        float constexpr kSaplingScaleTo = 1.f;
        std::uint32_t constexpr kGrowStepMs = 1000;             // the scale steps once a second
        float constexpr kSaplingSpacingYd = 1.5f;
        float constexpr kSaplingEdgeYd = 1.f;                   // a Sapling stands this far off every wall
        // Rule 48: the heroic Sapling count has no design cap; past this it is held (logged).
        std::uint32_t constexpr kBedSaplingsCeiling = 24;
        std::uint32_t constexpr kLiveAddsCeiling = 60;          // Saplings and Protectors alive at once
        std::uint32_t constexpr kLiveSeedsCeiling = 40;         // registry cap 256 (rule 49)

        // The tank spot (spec "Bots"): within 6 yd of the newest bed's center until his Trample starts casting.
        float constexpr kParkRadiusYd = 6.f;
        std::uint32_t constexpr kParkLifeMs = 60000;            // canceled at the cast or the next bed

        // TW2 Trample
        std::uint32_t constexpr kTrampleFirstMs = 8000;
        std::uint32_t constexpr kTrampleEveryMs = 12000;
        std::uint32_t constexpr kTrampleCastMs = 3000;
        float constexpr kTrampleRadiusYd = 12.f;
        inline constexpr NH<float> kTramplePct{ 60.f, 90.f };
        float constexpr kTrampleProtectorCutPct = 50.f;         // heroic: of a Protector's maximum health (question 2)

        // TW3 Grasping Vines (before every second Trample)
        std::uint32_t constexpr kVinesCastMs = 2000;
        // An unruled switch (designer question 1): the bar starts this long before its Trample's due time, so a
        // landed Vines starts the Trample at once (2 s early) and a kick leaves the Trample on its own time.
        std::uint32_t constexpr kVinesLeadMs = 4000;
        float constexpr kVinesRadiusYd = 15.f;
        inline constexpr NH<float> kVinesPct{ 30.f, 50.f };
        std::uint32_t constexpr kVinesRootMs = 3000;            // ruling 37: over the 2 s limit
        std::uint32_t constexpr kVinesEveryTramples = 2;

        // TW4 Entangle
        std::uint32_t constexpr kEntangleFirstMs = 10000;
        std::uint32_t constexpr kEntangleEveryMs = 15000;
        std::uint32_t constexpr kEntangleWarnMs = 2000;
        std::uint32_t constexpr kEntangleTargets = 2;
        float constexpr kEntangleRadiusYd = 4.f;
        inline constexpr NH<float> kEntanglePct{ 50.f, 70.f };
        float constexpr kPullStandYd = 3.f;                     // "pulled to his feet": this far in front of him
        float constexpr kPullSpeedXY = 25.f;
        float constexpr kPullMinSpeedZ = 5.f;

        // TW5 heroic Seeds on the Wind
        float constexpr kSeedThrowYd = 15.f;                    // outward from the Sapling, away from him
        float constexpr kSeedRadiusYd = 2.f;                    // the stamp's reach (VR: 1.5 yd marker)
        float constexpr kSeedMinFromBossYd = 13.f;              // always outside his 12 yd Trample
        std::uint32_t constexpr kSeedDwellMs = 2000;
        std::uint32_t constexpr kSeedLifeMs = 10000;            // then it sprouts into a new Sapling
        float constexpr kSeedBurstPct = 15.f;                   // to the stamper
        float constexpr kSeedLookScale = 0.15f;                 // the sprout look (the Sapling's own display)

        // TW6 the Protector's Trample
        std::uint32_t constexpr kProtTrampleFirstMs = 10000;    // after it hardens
        std::uint32_t constexpr kProtTrampleEveryMs = 10000;
        std::uint32_t constexpr kProtTrampleCastMs = 2000;
        float constexpr kProtTrampleRadiusYd = 8.f;
        inline constexpr NH<float> kProtTramplePct{ 40.f, 60.f };

        std::uint32_t constexpr kRetryMs = 1000;                // rule 15: a refused bar tries again in 1 s
        std::uint32_t constexpr kHeroicDamageTakenPct = 90;     // No Other Tool: Saplings take 90% less (aura)

        static_assert(kBedMarkerMs >= DireMaulRework::kWarningFloorMs, "TW1 warning under the 1.5 s floor");
        static_assert(kTrampleCastMs >= DireMaulRework::kWarningFloorMs, "TW2 warning under the 1.5 s floor");
        static_assert(kVinesCastMs >= DireMaulRework::kWarningFloorMs, "TW3 warning under the 1.5 s floor");
        static_assert(kEntangleWarnMs >= DireMaulRework::kWarningFloorMs, "TW4 warning under the 1.5 s floor");
        static_assert(kProtTrampleCastMs >= DireMaulRework::kWarningFloorMs, "TW6 warning under the 1.5 s floor");
        static_assert(kSeedLifeMs >= DireMaulRework::kWarningFloorMs, "TW5 warning under the 1.5 s floor");
        static_assert(kVinesRootMs == 3000, "ruling 37: the Vines root for 3 s");
        static_assert(kVinesLeadMs > kVinesCastMs, "a landed Vines must start the Trample early");
        static_assert(kVinesLeadMs + kTrampleCastMs < kTrampleEveryMs, "the Vines window fits between Tramples");
        static_assert(kSeedMinFromBossYd > kTrampleRadiusYd, "a seed lands outside his Trample");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His hall (NAVMESH West 1; handoff section 3.8)
    // ----------------------------------------------------------------------------------------------------------------

    struct Spot
    {
        float x;
        float y;
        float z;
    };

    Spot constexpr kSpawn{ 14.39f, 475.85f, -23.30f };          // creature 248035
    float constexpr kFloorZ = -23.3f;                           // the DB / vmap floor (rule 51; mesh -23.16)
    float constexpr kRoomZMin = -26.f;                          // the hall floor -23.2 to -20.5 (planter tops)
    float constexpr kRoomZMax = -19.f;                          // the ramp's foot reads -21.6

    // The sunken hall, x -41.8..68.8 by y 415.8..497.6, walls on 149 of 152 edge samples, the door corridor of 177221
    // in the north-west corner. The east side's notch (x about -6..34, y up to 448.2, bevelled to 453.8 at its ends)
    // is the ramp's foot climbing to the z -4 level: it is cut out, so a pulled boss never follows the ramp.
    inline std::array<Vec2, 12> constexpr kRoom{ {
        { -41.8f, 415.8f }, { -6.f, 415.8f }, { -6.f, 450.f }, { -2.f, 453.8f }, { 0.f, 448.2f }, { 28.f, 448.2f },
        { 32.f, 453.8f }, { 34.f, 450.f }, { 34.f, 415.8f }, { 68.8f, 415.8f }, { 68.8f, 497.6f }, { -41.8f, 497.6f },
    } };
    // The two raised planter boxes (M2 doodads, tops at z -20.8): no bed center, Sapling or seed on them.
    inline std::array<Vec2, 2> constexpr kPlanters{ { { 50.8f, 443.6f }, { -25.4f, 443.4f } } };
    float constexpr kPlanterKeepYd = 3.5f;

    inline Arena TendrisArena()
    {
        return Arena(ArenaRegion::Polygon(std::vector<Vec2>(kRoom.begin(), kRoom.end()), kRoomZMin, kRoomZMax));
    }

    inline Vec2 PlaneOf(Spot s)
    {
        return { s.x, s.y };
    }

    inline bool InRoom(Vec2 p)
    {
        return DungeonKit::PointInPolygon(kRoom, p);
    }

    inline bool InRoomBand(Vec2 p, float z)
    {
        return z >= kRoomZMin && z <= kRoomZMax && InRoom(p);
    }

    // The nearest distance from `p` to the hall's outline.
    inline float DistanceToRoomEdge(Vec2 p)
    {
        float best = 1e9f;
        for (std::size_t i = 0, j = kRoom.size() - 1; i < kRoom.size(); j = i++)
            best = std::min(best, DungeonKit::SegmentDistance(kRoom[j], kRoom[i], p));
        return best;
    }

    inline bool NearPlanter(Vec2 p, float extra = 0.f)
    {
        for (Vec2 const& planter : kPlanters)
            if (DungeonKit::Distance(planter, p) < kPlanterKeepYd + extra)
                return true;
        return false;
    }

    // On floor with `clearance` to every wall, off both planters.
    inline bool OnFloor(Vec2 p, float clearance)
    {
        return InRoom(p) && DistanceToRoomEdge(p) >= clearance && !NearPlanter(p);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW1: the beds
    // ----------------------------------------------------------------------------------------------------------------

    struct BedSize
    {
        std::uint32_t saplings = Tune::kBedSaplings;
        float radius = Tune::kBedRadiusYd;
        bool ceilingHit = false;    // rule 48: log it (heroic only)
    };

    // The `index`-th bed of a pull (0-based): normal 3 Saplings in 6 yd; heroic one more Sapling each bed (held at the
    // technical ceiling) in the same 6 yd (R23 A, a design cap, not logged).
    static_assert(Tune::kBedRadiusCapYd + Tune::kParkRadiusYd <= Tune::kTrampleRadiusYd,
        "R23 A: a Trample landing anywhere in the tank spot covers the whole heroic bed");
    constexpr BedSize BedSizeOf(bool heroic, std::uint32_t index)
    {
        if (!heroic)
            return {};
        BedSize size;
        std::uint64_t const want = std::uint64_t(Tune::kBedSaplings) + index;
        float const radius = Tune::kBedRadiusYd + Tune::kBedGrowthYd * float(index);
        if (want >= Tune::kBedSaplingsCeiling)
        {
            size.saplings = Tune::kBedSaplingsCeiling;
            size.ceilingHit = true;
        }
        else
            size.saplings = std::uint32_t(want);
        size.radius = radius < Tune::kBedRadiusCapYd ? radius : Tune::kBedRadiusCapYd;
        return size;
    }

    enum class BedPick : std::uint8_t
    {
        Whole,      // 15-25 yd from him, the whole bed on floor
        Narrowed,   // 15-25 yd, only a 6 yd disc on floor (a wide heroic bed: its Saplings are cut to the floor)
        Widened,    // 10-35 yd from him, a 6 yd disc on floor
        Fallback,   // a measured spot
    };

    inline char const* BedPickName(BedPick p)
    {
        switch (p)
        {
            case BedPick::Whole:
                return "whole";
            case BedPick::Narrowed:
                return "narrowed";
            case BedPick::Widened:
                return "widened";
            case BedPick::Fallback:
                return "fallback";
        }
        return "?";
    }

    struct BedCenter
    {
        Vec2 at;
        BedPick pick = BedPick::Whole;
    };

    // Spots the host test proves on floor with a whole 6 yd disc (the pick's last resort).
    inline std::array<Vec2, 8> constexpr kBedFallbacks{ {
        { 45.2f, 474.2f }, { -20.f, 475.f }, { -25.f, 430.f }, { 50.f, 430.f }, { 14.f, 485.f }, { 60.f, 470.f },
        { -35.f, 470.f }, { 14.f, 462.f },
    } };
    std::uint32_t constexpr kBedDraws = 64;

    // A bed center for him at `boss`: uniform draws on the ring (`rand01()` in [0, 1)); the whole bed on floor first,
    // then a 6 yd disc, then a wider ring; last the measured fallback nearest the ring's middle.
    template <class Rand01>
    BedCenter PickBedCenter(Rand01&& rand01, Vec2 boss, float radius)
    {
        struct Pass
        {
            float minYd;
            float maxYd;
            float clearance;
            BedPick pick;
        };
        float const narrow = std::min(radius, Tune::kBedRadiusYd);
        std::array<Pass, 3> const passes{ {
            { Tune::kBedRingMinYd, Tune::kBedRingMaxYd, radius, BedPick::Whole },
            { Tune::kBedRingMinYd, Tune::kBedRingMaxYd, narrow, BedPick::Narrowed },
            { 10.f, 35.f, narrow, BedPick::Widened },
        } };
        for (Pass const& pass : passes)
        {
            for (std::uint32_t i = 0; i < kBedDraws; ++i)
            {
                float const r = pass.minYd + (pass.maxYd - pass.minYd) * float(rand01());
                float const o = DungeonKit::kTwoPi * float(rand01());
                Vec2 const p = DungeonKit::Advance(boss, o, r);
                if (OnFloor(p, pass.clearance))
                    return { p, pass.pick };
            }
        }
        float const mid = 0.5f * (Tune::kBedRingMinYd + Tune::kBedRingMaxYd);
        Vec2 best = kBedFallbacks[0];
        float bestScore = 1e9f;
        for (Vec2 const& f : kBedFallbacks)
        {
            float const score = std::fabs(DungeonKit::Distance(f, boss) - mid);
            if (score < bestScore)
            {
                bestScore = score;
                best = f;
            }
        }
        return { best, BedPick::Fallback };
    }

    // `count` Sapling spots inside the bed (uniform over its disc), each on floor kSaplingEdgeYd off the walls and
    // kSaplingSpacingYd from the others when it can be; a crowded bed drops the spacing, and a spot that never lands on
    // floor takes the center.
    template <class Rand01>
    std::vector<Vec2> SaplingSpots(Rand01&& rand01, Vec2 center, float radius, std::uint32_t count)
    {
        std::vector<Vec2> out;
        out.reserve(count);
        for (std::uint32_t n = 0; n < count; ++n)
        {
            std::optional<Vec2> loose;
            std::optional<Vec2> spaced;
            for (std::uint32_t i = 0; i < 24 && !spaced; ++i)
            {
                float const r = radius * std::sqrt(float(rand01()));
                float const o = DungeonKit::kTwoPi * float(rand01());
                Vec2 const p = DungeonKit::Advance(center, o, r);
                if (!OnFloor(p, Tune::kSaplingEdgeYd))
                    continue;
                if (!loose)
                    loose = p;
                bool apart = true;
                for (Vec2 const& q : out)
                    apart = apart && DungeonKit::Distance(p, q) >= Tune::kSaplingSpacingYd;
                if (apart)
                    spaced = p;
            }
            out.push_back(spaced ? *spaced : loose ? *loose : center);
        }
        return out;
    }

    // A Sapling's look scale after `ageMs` of its `growMs`: 0.4 to 1.0 in whole steps of kGrowStepMs.
    constexpr float SaplingScale(std::uint32_t ageMs, std::uint32_t growMs)
    {
        if (!growMs || ageMs >= growMs)
            return Tune::kSaplingScaleTo;
        float const steps = float(ageMs / Tune::kGrowStepMs) * float(Tune::kGrowStepMs);
        return Tune::kSaplingScaleFrom + (Tune::kSaplingScaleTo - Tune::kSaplingScaleFrom) * steps / float(growMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW2 / TW6: the Tramples' reach (center to center, as the registry judges a player)
    // ----------------------------------------------------------------------------------------------------------------
    inline bool InTrample(Vec2 boss, Vec2 p)
    {
        return DungeonKit::Distance(boss, p) <= Tune::kTrampleRadiusYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW2 / TW3: the Trample clock and the Vines before every second one
    // ----------------------------------------------------------------------------------------------------------------

    // The n-th Trample (1-based) is preceded by Grasping Vines when n is even (the second, fourth ...).
    constexpr bool VinesBefore(std::uint32_t trampleNumber)
    {
        return trampleNumber && trampleNumber % Tune::kVinesEveryTramples == 0;
    }

    // Rule 11 (RB-17): the next due time never starves another beat.
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint32_t periodMs, std::uint64_t nowMs)
    {
        return std::max<std::uint64_t>(dueMs + periodMs, nowMs + periodMs / 2);
    }

    // TW1 heroic (R19 B, user 2026-12-08, CLEAR1): a heroic bed is laid as each Trample lands (the first at the pull),
    // never on a timer; normal keeps its 20 s timer.
    constexpr bool BedFollowsTrample(bool heroic)
    {
        return heroic;
    }

    std::uint64_t constexpr kNoBedDue = ~std::uint64_t(0);     // heroic: the next bed waits on a Trample landing

    // When the next bed is due after one was laid (due at `dueMs`, laid at `nowMs`).
    constexpr std::uint64_t NextBedDue(bool heroic, std::uint64_t dueMs, std::uint64_t nowMs)
    {
        return BedFollowsTrample(heroic) ? kNoBedDue : NextDue(dueMs, Tune::kBedEveryMs, nowMs);
    }

    // When the Vines bar starts for a Trample due at `trampleDueMs` (never before the pull).
    constexpr std::uint64_t VinesStartFor(std::uint64_t trampleDueMs)
    {
        return trampleDueMs > Tune::kVinesLeadMs ? trampleDueMs - Tune::kVinesLeadMs : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW4: the pull to his feet
    // ----------------------------------------------------------------------------------------------------------------

    // kPullStandYd in front of him toward the caught player (rule 44: on floor), else his own spot.
    inline Vec2 PullSpot(Vec2 boss, Vec2 player)
    {
        if (DungeonKit::Distance(boss, player) < 0.5f)
            return boss;
        Vec2 const p = DungeonKit::Advance(boss, DungeonKit::BearingTo(boss, player), Tune::kPullStandYd);
        return OnFloor(p, 1.f) ? p : boss;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW5 heroic: where a seed lands
    // ----------------------------------------------------------------------------------------------------------------

    enum class SeedPick : std::uint8_t
    {
        Straight,   // 15 yd straight out from him through the Sapling
        Nearer,     // the same line, cut short by a wall (still outside his Trample)
        Turned,     // 15 yd from the Sapling at a turned bearing
        Fallback,   // any floor spot 13-25 yd from him
        None,       // nothing on floor (logged; no seed)
    };

    inline char const* SeedPickName(SeedPick p)
    {
        switch (p)
        {
            case SeedPick::Straight:
                return "straight";
            case SeedPick::Nearer:
                return "nearer";
            case SeedPick::Turned:
                return "turned";
            case SeedPick::Fallback:
                return "fallback";
            case SeedPick::None:
                return "none";
        }
        return "?";
    }

    struct SeedSpot
    {
        Vec2 at;
        SeedPick pick = SeedPick::None;
    };

    inline bool SeedSpotValid(Vec2 boss, Vec2 p)
    {
        return OnFloor(p, Tune::kSeedRadiusYd) && DungeonKit::Distance(boss, p) >= Tune::kSeedMinFromBossYd;
    }

    // A seed thrown from a Sapling his Trample killed (NAVMESH: the straight throw lands on floor 65% of the time; the
    // rest land nearer on the same line, then at a turned bearing, then anywhere 13-25 yd from him).
    template <class Rand01>
    SeedSpot PickSeedSpot(Rand01&& rand01, Vec2 boss, Vec2 sapling)
    {
        float const out = DungeonKit::Distance(boss, sapling) > 0.5f ? DungeonKit::BearingTo(boss, sapling)
                                                                     : DungeonKit::kTwoPi * float(rand01());
        Vec2 const straight = DungeonKit::Advance(sapling, out, Tune::kSeedThrowYd);
        if (SeedSpotValid(boss, straight))
            return { straight, SeedPick::Straight };
        for (float d = Tune::kSeedThrowYd - 1.f; d >= 1.f; d -= 1.f)
        {
            Vec2 const p = DungeonKit::Advance(sapling, out, d);
            if (SeedSpotValid(boss, p))
                return { p, SeedPick::Nearer };
        }
        for (float deg : { 20.f, -20.f, 40.f, -40.f, 60.f, -60.f, 90.f, -90.f, 120.f, -120.f, 150.f, -150.f })
        {
            Vec2 const p = DungeonKit::Advance(sapling, out + deg * DungeonKit::kPi / 180.f, Tune::kSeedThrowYd);
            if (SeedSpotValid(boss, p))
                return { p, SeedPick::Turned };
        }
        for (std::uint32_t i = 0; i < 64; ++i)
        {
            float const r = Tune::kSeedMinFromBossYd + (25.f - Tune::kSeedMinFromBossYd) * float(rand01());
            Vec2 const p = DungeonKit::Advance(boss, DungeonKit::kTwoPi * float(rand01()), r);
            if (SeedSpotValid(boss, p))
                return { p, SeedPick::Fallback };
        }
        return { sapling, SeedPick::None };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float SecondsToKill(std::uint32_t health, float dps)
    {
        return dps > 0.f ? float(health) / dps : 1e9f;
    }
}

#endif
