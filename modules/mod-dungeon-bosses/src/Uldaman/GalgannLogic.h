/*
 * mod-dungeon-bosses, Uldaman D6: Galgann Firehammer (7291), the pure, host-testable part (no engine headers;
 * tests/uldaman_galgann_test.cpp). The spell ids of kSpellsGalgann (214950-214989), the registry tags (the
 * uldaman-shapes drill's Galgann block 80-89, LESSONS A.3 #4), the text groups, the four Blasting Charges (section 7
 * #21 A), the tuning (`namespace Tune`, handoff section 3.5 rule 24) and the rules a host test pins: the charge pick
 * (a live charge, never the last lighting's while another is live, never one with a fuse running, a run of at least
 * the warning floor), the fuse count (heroic two from the second lighting), the four-charge cap, the cave-in half
 * circle (the hit set the registry cone uses), the smoke stacks, the firebomb count and the throw's look delay, the
 * normal "fuses and bombs never overlap" holds, the beat clocks (rule 11).
 *
 * Build spec: docs/dungeons/uldaman-rework.md "## Galgann Firehammer" (GF0-GF5, Build spec 1804), rulings 21, 22, 23
 * and 36; handoff section 3.5 row D6, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (his cave), 3.9
 * row 7, section 7 #10 A (Amplify Flames a Magic dispel), #21 A (the charge spots), #24 A (the fuse open to any player
 * without Amplify Flames), #25 A, #26 (h) A, #27 A, section 10. Health is UldamanRework.h Health: never restated here.
 *
 * No stock code is mirrored: the stock unit ran SmartAI 7291 (Amplify Flames 9482, Fire Nova 11969, Flame Lash 3356,
 * Flame Shock 8053; dropped by rev_galgann_firehammer_uldaman.sql); every spell is a new row in the slice (rule 16).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_GALGANN_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_GALGANN_LOGIC_H

#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace UldamanGalgann
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kSpellsGalgann;
    using UldamanRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (UldamanRework.h; ids.yaml reservation `uldaman`).
    inline constexpr UldamanRework::IdSlice kSpellSlice = kSpellsGalgann;

    // Declared in apps/dbc-tools source/npcs/uldaman/galgann_firehammer.py (same ids; lib/test_uldaman_galgann.py pins
    // each name to its offset).
    enum GalgannSpells : std::uint32_t
    {
        SPELL_FUSE_EMBERS           = kSpellSlice.first + 0,    // GF1: the burning head's embers (a State on 301236)
        SPELL_FUSE_SNUFF            = kSpellSlice.first + 1,    // GF1: the snuffer's burn, resolve copy (Fire)
        SPELL_CAVE_IN_BLAST         = kSpellSlice.first + 2,    // GF2: the 8 yd half circle, resolve copy (Fire)
        SPELL_CAVE_IN_SHAKE         = kSpellSlice.first + 3,    // GF2: everyone in the cave, resolve copy (Fire)
        SPELL_BURNING_RUBBLE        = kSpellSlice.first + 4,    // GF2: the lasting zone's tick, resolve copy (Fire)
        SPELL_RUBBLE_SLOW           = kSpellSlice.first + 5,    // GF2: -50% speed, the rubble's rider (2 s)
        SPELL_BLAST_LOOK            = kSpellSlice.first + 6,    // GF2: the blast on the charge (SV 1463)
        SPELL_FALL_LOOK             = kSpellSlice.first + 7,    // GF2: the rock spray at the wall (SV 7443)
        SPELL_FALL_RING_LOOK        = kSpellSlice.first + 8,    // GF2: the dust ring (SV 13495)
        SPELL_RUBBLE_LOOK           = kSpellSlice.first + 9,    // GF2: the burning rubble (SV 90651) on a stalker
        SPELL_FIREBOMB_THROW        = kSpellSlice.first + 10,   // GF3: the lob, a missile at the landing stalker
        SPELL_FIREBOMB_HIT          = kSpellSlice.first + 11,   // GF3: the 5 yd landing, resolve copy (Fire)
        SPELL_AMPLIFY_FLAMES        = kSpellSlice.first + 12,   // GF4: Magic, +50% Fire taken, 15 s
        SPELL_CHOKING_SMOKE         = kSpellSlice.first + 13,   // GF5 heroic: the stacks on everyone (look, count)
        SPELL_CHOKING_SMOKE_HIT     = kSpellSlice.first + 14,   // GF5 heroic: 1% a second a stack, resolve copy (Fire)
        // kSpellSlice.first + 15 .. kSpellSlice.last (214965-214989): spare
    };
    std::uint32_t constexpr kSpellCount = 15;
    static_assert(kSpellSlice.Contains(SPELL_FUSE_EMBERS) && kSpellSlice.Contains(SPELL_CHOKING_SMOKE_HIT),
        "Galgann's spells sit in the slice");

    // Registry tags: the uldaman-shapes drill's Galgann block 80-89 (BM MechanicDrill.h, WP-G2 row 7; change both
    // together, LESSONS A.3 #4). 82, 85 and 86 are unavoidable or the soak's own cost (not drilled as gates); 87 is the
    // bots' park (no damage). 88-89: spare.
    enum GalgannTags : std::uint32_t
    {
        // GF1: the burning head. Drill only: live it is the kit's CrawlPickups touch Soak (MissedSoak Never) and never
        // posts; a missed head shows live as 81 and 82.
        TAG_FUSE        = 80,
        TAG_CAVE_IN     = 81,   // GF2: the 8 yd half circle at the charge, registered with the fuse
        TAG_SHAKE       = 82,   // GF2: everyone in the cave at a blow (the group failure)
        TAG_RUBBLE      = 83,   // GF2: Burning Rubble, lasting
        TAG_FIREBOMB    = 84,   // GF3: a 5 yd landing circle
        TAG_SNUFF       = 85,   // GF1: the snuffer's burn
        TAG_SMOKE       = 86,   // GF5 heroic: Choking Smoke's tick
        TAG_PARK        = 87,   // the bots' tank holds him in the cave's middle (no damage, no marker)
    };

    // The drill's names for the gated tags (lib/test_uldaman_galgann.py diffs them against MechanicDrill.h once WP-G2
    // has written row 7 and BM_SRC is set; skipped until then).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 4> kDrillTags{ {
        { TAG_FUSE, "kUlTagFuse" },
        { TAG_CAVE_IN, "kUlTagCaveIn" },
        { TAG_RUBBLE, "kUlTagRubble" },
        { TAG_FIREBOMB, "kUlTagFirebomb" },
    } };

    // Texts (creature_text 7291; line 0 is stock, the rest SP's lines, rev_galgann_firehammer_uldaman.sql).
    enum GalgannTexts : std::uint8_t
    {
        SAY_AGGRO       = 0,    // yell (stock)
        SAY_FUSE        = 1,    // yell, GF1
        EMOTE_BLAST     = 2,    // 41, GF2
        SAY_FIREBOMBS   = 3,    // yell, GF3
        EMOTE_SMOKE     = 4,    // 41, GF5 heroic
        SAY_DEATH       = 5,    // yell
    };

    // `.dbtest uldaman galgann <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum GalgannActions : std::int32_t
    {
        ACTION_TEST_FUSE        = 1,    // the next lighting now (its count as the rules pick it)
        ACTION_TEST_FUSE_TWO    = 2,    // two fuses now (any difficulty)
        ACTION_TEST_BLOW        = 3,    // blow the next live charge with no fuse on it now (as if a fuse arrived)
        ACTION_TEST_BOMBS       = 4,    // a firebomb volley now
        ACTION_TEST_AMPLIFY     = 5,    // Amplify Flames now
    };

    enum GalgannData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_LIGHTINGS     = 2,
        DATA_TEST_BLOWN         = 3,
        DATA_TEST_SNUFFED       = 4,
        DATA_TEST_LIVE_FUSES    = 5,
        DATA_TEST_VOLLEYS       = 6,
    };

    std::uint32_t constexpr kNoCharge = 0xFFFFFFFFu;

    // ----------------------------------------------------------------------------------------------------------------
    // The cave and the four Blasting Charges (section 7 #21 A; handoff section 3.8; NAVMESH 6)
    // ----------------------------------------------------------------------------------------------------------------
    // The cave's largest free disc (r 10.1): the bots' tank holds him here, so every fuse runs 12 to 17 yd.
    inline constexpr Vec2 kCaveMiddle{ 1.2f, 411.2f };
    float constexpr kParkYd = 5.f;

    std::size_t constexpr kChargeCount = 4;
    // The set 12 to 17 yd from the middle, pairs 14.6 yd or more apart, a 4 yd passage at the cap (#21 A). Wall spots:
    // the floor height is read at the summon.
    inline constexpr std::array<Vec2, kChargeCount> kChargeSpots{ {
        { -14.2f, 413.8f },
        { -6.8f, 401.2f },
        { -2.2f, 422.8f },
        { 18.2f, 411.2f },
    } };
    std::uint8_t constexpr kAllCharges = 0xF;

    // A cave-in is a half circle against the charge's wall, facing into the cave: the charge's facing looks at the
    // cave's middle (the nearest wall is behind every one of the four spots, NAVMESH 6).
    inline float ChargeFacing(std::size_t i)
    {
        return DungeonKit::BearingTo(kChargeSpots[i], kCaveMiddle);
    }

    constexpr std::uint8_t BitOf(std::size_t i)
    {
        return static_cast<std::uint8_t>(1u << i);
    }

    constexpr std::uint32_t CountOf(std::uint8_t mask)
    {
        std::uint32_t n = 0;
        for (std::size_t i = 0; i < kChargeCount; ++i)
            if (mask & BitOf(i))
                ++n;
        return n;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SP Build spec 1804 and "Tuning starting points"; ruling 36: heroic passes as built; section 7 #25 A: the
    // guesses as written; rule 24)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // GF1 Fire in the Hole: first at 15 s, then every 30 s (heroic 22 s); heroic two at once from the second
        // lighting. The head starts kFuseStartYd from his center along its line and runs to its charge at 3 yd/s
        // (heroic 4) along the floor; one player without Amplify Flames touching it (2 yd) snuffs it: 15% (heroic
        // 25%) to that player, no Weakened (a soak).
        std::uint32_t constexpr kFuseFirstMs = 15000;
        inline constexpr NH<std::uint32_t> kFuseEveryMs{ 30000, 22000 };
        inline constexpr NH<float> kFuseSpeed{ 3.f, 4.f };
        float constexpr kFuseTouchYd = 2.f;
        float constexpr kFuseZBandYd = 6.f;
        float constexpr kFuseReachYd = 2.f;         // the head arrives this close to its charge (2D)
        // R-2-S2B M1: the head starts this far out along its line, so two heads aimed at different charges never lie
        // on one spot at his feet (from the park the heroic pair start 3 yd or more apart).
        float constexpr kFuseStartYd = 3.f;
        // R-2-S2B M1: a player who snuffed a head cannot snuff another for this long (the kit's retakeGap): heroic's
        // two heads need two stompers. Longer than a heroic head's life from the park (12 yd at 4 yd/s, 3.5 s), far
        // shorter than the next lighting (22 s).
        std::uint32_t constexpr kFuseRetakeMs = 4000;
        inline constexpr NH<float> kSnuffPct{ 15.f, 25.f };
        std::uint32_t constexpr kHeroicTwoFrom = 1; // the lighting index (0-based) from which heroic lights two
        // A charge nearer than this to his feet is lit only when no other live charge is farther: the run is the
        // warning. The head starts kFuseStartYd out, so a run under the warning floor plus half a second lies still
        // first for the difference (FuseWaitMs; the host test pins every run).
        float constexpr kMinRunYd = 10.f;
        // The head crawls the straight floor line (the kit's FloorPathOnMap: no pathfinding), so the cave-in's
        // registry warning is that run (less the reach) plus this margin (the kit polls the head every 250 ms); the
        // fuse's own life is the same, so a stalled head blows at the zone's resolve. A head that arrives first
        // detonates the zone (it resolves on the registry's next tick).
        std::uint32_t constexpr kCaveInMarginMs = 500;
        std::uint32_t constexpr kMinFuseWarnMs = kWarningFloorMs + 500;   // a shorter run waits first (FuseWaitMs)
        std::uint32_t constexpr kFuseRepathMs = 1000;

        // GF2 Cave-in: an 8 yd half circle at the charge facing into the cave, 50% (heroic 75%) and no Weakened
        // (SP: "the hit" is its penalty; the run is the warning); everyone in the cave 10% (heroic 15%), the group
        // failure. Each charge blows once (four at most), and Burning Rubble stays for the fight: 10% (heroic 20%) a
        // second and -50% speed (the rider, 2 s, refreshed each tick).
        float constexpr kCaveInYd = 8.f;
        float constexpr kCaveInDeg = 180.f;
        inline constexpr NH<float> kBlastPct{ 50.f, 75.f };
        inline constexpr NH<float> kShakePct{ 10.f, 15.f };
        inline constexpr NH<float> kRubblePct{ 10.f, 20.f };
        std::uint32_t constexpr kRubbleTickMs = 1000;
        std::uint32_t constexpr kRubbleLifeMs = 900000;     // the fight (the cleanup or his death ends it sooner)
        std::uint32_t constexpr kRubbleSlowMs = 2000;
        float constexpr kRubbleSlowPct = 50.f;
        // The rubble look (SV 90651, a 10.3 yd quad) stands on a stalker at the half circle's area centroid
        // (4r / 3pi = 3.4 yd in front of the charge).
        float constexpr kRubbleLookAheadYd = 3.4f;
        float constexpr kBrokenKegScale = 0.4f;             // _visuals.py KEG_BROKEN_SCALE (CDI 90876)

        // GF3 Firebombs: first at 8 s, every 15 s (heroic 12 s); 3 (heroic 5) random players' spots, one each, the
        // tank included; a 5 yd circle, 2 s flight; 30% (heroic 45%) and Weakened. Normal: never during a fuse's run
        // (a volley due while a head burns waits for it; a lighting due while bombs fly waits for them to land).
        std::uint32_t constexpr kBombFirstMs = 8000;
        inline constexpr NH<std::uint32_t> kBombEveryMs{ 15000, 12000 };
        inline constexpr NH<std::uint32_t> kBombCount{ 3, 5 };
        float constexpr kBombYd = 5.f;
        std::uint32_t constexpr kBombFlightMs = 2000;
        static_assert(kBombFlightMs >= kWarningFloorMs, "the firebombs' flight meets the warning floor");
        inline constexpr NH<float> kBombPct{ 30.f, 45.f };
        float constexpr kBombMissileSpeed = 15.f;           // yd/s: the lob is cast so it lands with the circle
        std::uint32_t constexpr kBombStalkerMs = 3000;
        std::uint32_t constexpr kHoldGapMs = 500;           // normal: the held beat goes this long after the other

        // GF4 Amplify Flames: first at 5 s, every 20 s, a random player in the cave, the tank included: Magic, 15 s,
        // +50% Fire damage taken (the aura's own number; every hit of his is Fire). The bots dispel it (s7 #10 A) and
        // never take a fuse with it (s7 #24 A: nobody with it can).
        std::uint32_t constexpr kAmplifyFirstMs = 5000;
        std::uint32_t constexpr kAmplifyEveryMs = 20000;
        std::uint32_t constexpr kAmplifyMs = 15000;
        float constexpr kAmplifyTakenPct = 50.f;
        std::uint8_t constexpr kAmplifyDispelPriority = 2;

        // GF5 Choking Smoke (heroic): every blown charge adds a stack on everyone for the rest of the fight; 1% a
        // second a stack (Fire), up to 4. The stacks and the hit are reasserted every second (rule 25).
        float constexpr kSmokePctPerStack = 1.f;
        std::uint32_t constexpr kSmokeTickMs = 1000;
        static_assert(kSmokeTickMs >= 1000, "rule 25: the smoke reasserts every second");
        std::uint32_t constexpr kSmokeStackLimit = 4;

        // The park: the bots' tank brings him to the cave's middle and holds him there (re-registered before it ends).
        std::uint32_t constexpr kParkMs = 120000;
        std::uint32_t constexpr kParkRenewMs = 110000;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11: no beat starves another; a beat due during a hold keeps its cadence.
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // GF1: how many fuses a lighting wants (heroic two from the second; the live charges cap it at the pick).
    constexpr std::uint32_t FuseCount(bool heroic, std::uint32_t lightingIndex)
    {
        return heroic && lightingIndex >= Tune::kHeroicTwoFrom ? 2u : 1u;
    }

    // GF2: a lighting needs a live charge with no fuse on it; with all four blown there are no more fuses.
    constexpr bool CanLight(std::uint8_t blownMask, std::uint8_t busyMask)
    {
        return (kAllCharges & static_cast<std::uint8_t>(~(blownMask | busyMask))) != 0;
    }

    // GF1: the charges a lighting aims at: up to `count` distinct live charges with no fuse running on them, drawn by
    // `roll`. Preference, in order: a run of at least kMinRunYd from `from` and not one of the last lighting's
    // (`lastMask`, SP "never the last one"); then any long run; then the short runs, farthest first. Deterministic in
    // `roll`.
    inline std::vector<std::size_t> PickCharges(std::uint8_t blownMask, std::uint8_t busyMask, std::uint8_t lastMask,
        Vec2 from, std::uint32_t count, std::uint32_t roll)
    {
        std::vector<std::size_t> picked;
        auto open = [&](std::size_t i)
        {
            return !((blownMask | busyMask) & BitOf(i)) && std::find(picked.begin(), picked.end(), i) == picked.end();
        };
        auto longRun = [&](std::size_t i) { return DungeonKit::Distance(from, kChargeSpots[i]) >= Tune::kMinRunYd; };
        auto takeFrom = [&](auto&& accept)
        {
            std::vector<std::size_t> pool;
            for (std::size_t i = 0; i < kChargeCount; ++i)
                if (open(i) && accept(i))
                    pool.push_back(i);
            while (!pool.empty() && picked.size() < count)
            {
                std::size_t const at = (roll % 7919u) % pool.size();
                picked.push_back(pool[at]);
                pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(at));
                roll = roll / 3u + 17u;
            }
        };
        takeFrom([&](std::size_t i) { return longRun(i) && !(lastMask & BitOf(i)); });
        takeFrom(longRun);
        if (picked.size() < count)
        {
            std::vector<std::size_t> rest;
            for (std::size_t i = 0; i < kChargeCount; ++i)
                if (open(i))
                    rest.push_back(i);
            std::sort(rest.begin(), rest.end(), [&](std::size_t a, std::size_t b)
            {
                return DungeonKit::Distance(from, kChargeSpots[a]) > DungeonKit::Distance(from, kChargeSpots[b]);
            });
            for (std::size_t i : rest)
                if (picked.size() < count)
                    picked.push_back(i);
        }
        return picked;
    }

    // GF1 (R-2-S2B M1): where the head starts: kFuseStartYd from `from` (his center) along the line to `spot`, never
    // past its reach of the charge (a charge at his feet keeps the head on him).
    inline Vec2 FuseStart(Vec2 from, Vec2 spot)
    {
        float const dist = DungeonKit::Distance(from, spot);
        float const out = std::min(Tune::kFuseStartYd, std::max(0.f, dist - Tune::kFuseReachYd));
        return out > 0.f ? DungeonKit::Advance(from, DungeonKit::BearingTo(from, spot), out) : from;
    }

    // GF1: the head's run from its start to a charge `distYd` away, less its reach, at the fuse's speed.
    inline std::uint32_t FuseRunMs(float distYd, float speed)
    {
        float const runYd = std::max(0.f, distYd - Tune::kFuseReachYd);
        return speed > 0.f ? static_cast<std::uint32_t>(std::lround(runYd / speed * 1000.f)) : 0u;
    }

    // GF1: a run shorter than the warning floor plus half a second (only when no farther charge is live) starts with
    // the head lying still at its start for the difference: the run is the warning (rule 24).
    inline std::uint32_t FuseWaitMs(float distYd, float speed)
    {
        std::uint32_t const run = FuseRunMs(distYd, speed);
        return run < Tune::kMinFuseWarnMs ? Tune::kMinFuseWarnMs - run : 0u;
    }

    // GF1 / GF2: the cave-in's warning (and the fuse's life): the wait, the run and the margin.
    inline std::uint32_t CaveInWarnMs(float distYd, float speed)
    {
        return FuseWaitMs(distYd, speed) + FuseRunMs(distYd, speed) + Tune::kCaveInMarginMs;
    }

    // GF2: is `p` inside charge `i`'s half circle (the hit set the registry cone draws and judges; RB-36)?
    inline bool InCaveIn(std::size_t i, Vec2 p)
    {
        return DungeonKit::InFrontalCone(kChargeSpots[i], ChargeFacing(i), p, Tune::kCaveInDeg, Tune::kCaveInYd);
    }

    // GF5 (heroic): one stack per blown charge (four at most), and the percent a second they deal.
    constexpr std::uint32_t SmokeStacks(bool heroic, std::uint8_t blownMask)
    {
        return heroic ? std::min(CountOf(blownMask), Tune::kSmokeStackLimit) : 0u;
    }

    constexpr float SmokePct(std::uint32_t stacks)
    {
        return Tune::kSmokePctPerStack * static_cast<float>(stacks);
    }

    // GF3: the bombs of a volley: one per player up to the count (heroic five: everyone in a group of five).
    constexpr std::uint32_t BombCount(bool heroic, std::uint32_t players)
    {
        return std::min(Tune::kBombCount(heroic), players);
    }

    // GF3: the lob leaves this long after the throw so it lands with the circle (a far one leaves at once).
    inline std::uint32_t ThrowDelayMs(float distYd)
    {
        float const flight = distYd / Tune::kBombMissileSpeed * 1000.f;
        return flight >= static_cast<float>(Tune::kBombFlightMs) ? 0u
            : static_cast<std::uint32_t>(std::lround(static_cast<float>(Tune::kBombFlightMs) - flight));
    }

    // Normal: fuses and bombs never overlap (SP Roles' response cap). Heroic: never held.
    constexpr bool HoldBombs(bool heroic, bool fuseBurning)
    {
        return !heroic && fuseBurning;
    }

    constexpr bool HoldFuse(bool heroic, std::uint32_t now, std::uint32_t bombsLandAt)
    {
        return !heroic && now < bombsLandAt;
    }
}

#endif
