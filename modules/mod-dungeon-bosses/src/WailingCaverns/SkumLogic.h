/*
 * mod-dungeon-bosses, Wailing Caverns D5: Skum (3674), the pure, host-testable part (no engine headers). The spell ids
 * of kSpellsSkum (219670-219709), the creature and GO ids of his slice (301780-301784, 301551-301553), the registry
 * tags (drill row 6's block 690-699, HANDOFF s3.9), the tuning (`namespace Tune`, rule 24) and the rules a host test
 * pins: the Static meters (DungeonKitStatic.h, the Electrocutioner's copy), the drain trips and the stalagmites' drain,
 * the Stampede lane clipped at the wall (s7 #19 A), Charged, the Chained Bolt's jumps, the discharges, the Live Floor's
 * quarters and the floor-validated picks (rule 82). Build spec: docs/dungeons/wailing-caverns-rework.md "Skum"
 * (S:1049-1201, Build spec 1162-1185), rulings 40-43; HANDOFF s3.5 D5 and its kick, dispel and immunity table, s3.6,
 * s3.8, s3.9 row 6, s7 #19 A, #28 A, s10. Tested by tests/wailing_caverns_skum_test.cpp. Health is
 * WailingCavernsRework.h Health::kSkum: never restated here.
 *
 * No stock code is mirrored: the stock unit ran SmartAI 3674 row 0 (Chained Bolt 6254, dropped by the S0 rev). The
 * Static meter is the kit's DungeonKit::StaticMeter (KT-WC's copy of this repository's Gnomeregan StaticCharge); the
 * chain order below is a copy of this repository's GnomerElectro::ChainOrder (Gnomeregan is frozen, rule 65).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_SKUM_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_SKUM_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitStatic.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace WailingSkum
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using WailingCavernsRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (WailingCavernsRework.h; ids.yaml reservation `wailing_caverns`).
    inline constexpr WailingCavernsRework::IdSlice kSpellSlice = WailingCavernsRework::kSpellsSkum;

    // Declared in apps/dbc-tools source/npcs/wailing_caverns/skum.py (same ids; lib/test_wailing_caverns_skum.py pins
    // each name to its offset).
    enum SkumSpells : std::uint32_t
    {
        SPELL_STATIC                = kSpellSlice.first + 0,    // a player's meter (stacks, SV 7867)
        SPELL_SKUM_STATIC           = kSpellSlice.first + 1,    // his own meter when dragged (stacks, SV 90751)
        SPELL_CHARGED               = kSpellSlice.first + 2,    // heroic: +10% damage a stack (MOD_DAMAGE_PERCENT_DONE)
        SPELL_DISCHARGE_HIT         = kSpellSlice.first + 3,    // a player's discharge on the carrier: resolve copy
        SPELL_DISCHARGE_BOLT_HIT    = kSpellSlice.first + 4,    // the discharge's bolt on the others: resolve copy
        SPELL_DISCHARGE_LOOK        = kSpellSlice.first + 5,    // SV 3 on a stalker at the carrier (or on him)
        SPELL_SKUM_DISCHARGE_HIT    = kSpellSlice.first + 6,    // his own discharge on the room: resolve copy
        SPELL_STAMPEDE_PAW          = kSpellSlice.first + 7,    // the 2.5 s bar (Physical, InterruptFlags 0)
        SPELL_STAMPEDE_HIT          = kSpellSlice.first + 8,    // a pass through a player: resolve copy
        SPELL_STAMPEDE_LOOK         = kSpellSlice.first + 9,    // SV 867 on him at each pass
        SPELL_DUST_LOOK             = kSpellSlice.first + 10,   // SV 12200: the paw, a stalagmite broken or spent
        SPELL_POOL_HIT              = kSpellSlice.first + 11,   // Sparking Pool's landing: resolve copy
        SPELL_POOL_LINGER           = kSpellSlice.first + 12,   // Sparking Pool's 20 s: resolve copy
        SPELL_CHAINED_BOLT          = kSpellSlice.first + 13,   // the 1.8 s cast (Nature, kickable: s7 #28 A)
        SPELL_CHAINED_BOLT_HIT      = kSpellSlice.first + 14,   // each struck player: resolve copy
        SPELL_STALACTITE_HIT        = kSpellSlice.first + 15,   // heroic: the falling stalagmite's 4 yd: resolve copy
        SPELL_STALACTITE_LOOK       = kSpellSlice.first + 16,   // heroic: SV 8083 at the impact
        SPELL_LIVE_FLOOR_HIT        = kSpellSlice.first + 17,   // heroic: the floor going live: resolve copy
        SPELL_LIVE_FLOOR_BURN       = kSpellSlice.first + 18,   // heroic: its 6 s: resolve copy
        // kSpellSlice.first + 19 .. kSpellSlice.last (219689-219709): spare
    };
    std::uint32_t constexpr kSpellCount = 19;
    static_assert(kSpellSlice.Contains(SPELL_STATIC) && kSpellSlice.Contains(SPELL_LIVE_FLOOR_BURN),
        "Skum's spells sit in the slice");

    // Creatures 301780-301784 (WailingCavernsRework.h comment: D5's slice; DT skum.py), GOs 301551-301553.
    enum SkumUnits : std::uint32_t
    {
        NPC_SKUM_STALKER            = 301780,   // invisible: the discharge, impact and dust looks (3 s)
        NPC_SPARK_DISC              = 301781,   // the lightning disc (90832 at 4 / 4.8) under a Sparking Pool's 20 s
        // 301782-301784 spare
        GO_STALAGMITE               = 301551,   // heroic: the drain spot (GODI 5073)
        GO_FALLING_STALACTITE       = 301552,   // heroic: the ceiling piece over a marked spot (GODI 5072)
        // 301553 spare
    };

    // Registry tags: drill row 6's block 690-699 (HANDOFF s3.9; G1-B adds the drill and its constants with these
    // names to BM MechanicDrill.h: change both together, rule 29 / B15). Every tag below is posted by the live fight;
    // 699 is left to the drill's own judge.
    enum SkumTags : std::uint32_t
    {
        TAG_STAMPEDE            = 690,  // the 8 yd lane, out and back (both difficulties)
        TAG_SPARKING_POOL       = 691,  // the 4 yd landing and its 20 s (both)
        TAG_FALLING_STALACTITE  = 692,  // heroic: the 4 yd marker at a wall impact
        TAG_CHAINED_BOLT        = 693,  // the 8 yd Spread during the cast, and the jumps' hits (both)
        TAG_DISCHARGE           = 694,  // a player's discharge: the carrier and the bolt (both)
        TAG_SKUM_DISCHARGE      = 695,  // his own discharge on the room (both)
        TAG_DRAIN               = 696,  // heroic: a drain trip's Stack on the nearest stalagmite
        TAG_PARK                = 697,  // heroic: the tank parks him beside a stalagmite (tank only, no telegraph)
        TAG_LIVE_FLOOR          = 698,  // heroic: the three live quarters (going live and the burn)
        TAG_DRILL_JUDGE         = 699,  // drill only (G1-B)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 10> kDrillTags{ {
        { TAG_STAMPEDE, "kWcTagSkumStampede" },
        { TAG_SPARKING_POOL, "kWcTagSkumPool" },
        { TAG_FALLING_STALACTITE, "kWcTagSkumStalactite" },
        { TAG_CHAINED_BOLT, "kWcTagSkumChainedBolt" },
        { TAG_DISCHARGE, "kWcTagSkumDischarge" },
        { TAG_SKUM_DISCHARGE, "kWcTagSkumOwnDischarge" },
        { TAG_DRAIN, "kWcTagSkumDrain" },
        { TAG_PARK, "kWcTagSkumPark" },
        { TAG_LIVE_FLOOR, "kWcTagSkumLiveFloor" },
        { TAG_DRILL_JUDGE, "kWcTagSkumJudge" },
    } };

    // `.dbtest wailing skum <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum SkumActions : std::int32_t
    {
        ACTION_TEST_STAMPEDE    = 1,
        ACTION_TEST_POOL        = 2,
        ACTION_TEST_BOLT        = 3,
        ACTION_TEST_STATIC      = 4,    // every player's meter one short of the discharge
        ACTION_TEST_SKUM_STATIC = 5,    // his meter one short of the discharge
        ACTION_TEST_FLOOR       = 6,    // heroic
        ACTION_TEST_STALACTITE  = 7,    // heroic: one falls now
        ACTION_TEST_CHARGED     = 8,    // heroic: +1 Charged
    };

    enum SkumData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_STAMPEDES     = 2,
        DATA_TEST_POOLS         = 3,
        DATA_TEST_BOLTS         = 4,
        DATA_TEST_KICKED        = 5,
        DATA_TEST_DISCHARGES    = 6,
        DATA_TEST_CHARGED       = 7,
        DATA_TEST_STALAGMITES   = 8,
    };

    std::uint32_t constexpr kPointLaneEnd = 1;      // MovePoint ids of the Stampede's two runs
    std::uint32_t constexpr kPointLaneHome = 2;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (S Build spec 1162-1185, "Heroic", "Checks"; rulings 41-43; s7 #19 A, #28 A, #29 A: the spec's numbers as
    // written; rule 24: every unruled number is a named switch)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        std::uint32_t constexpr kStackLimit = 255;      // the client's counter (rule 25)
        std::uint32_t constexpr kReassertMs = 1000;     // rule 25: Charged and his meter re-set every second

        // Static (the Electrocutioner's numbers, DungeonKitStatic.h): +1 a yd, normal drains 2 a second standing still,
        // heroic never (only a stalagmite takes it), discharge at 20. Sampled every 250 ms on the room's floor (rule 5;
        // off it the meter holds). Named switch (Gnomeregan STAGE-R-1-A DQ2's precedent): it counts from 5 s after the
        // pull, so walking in and taking a spot is free.
        std::uint32_t constexpr kStaticSampleMs = DungeonKit::StaticMeter::Tune::kSampleMs;
        std::uint32_t constexpr kStaticGraceMs = 5000;
        std::uint32_t constexpr kStaticAuraMs = 5000;   // the player aura's life, refreshed while it shows
        std::uint32_t constexpr kMoveCostAbove = DungeonKit::StaticMeter::Tune::kBotStandAbove;     // 12 (BM MoveCost)
        // R-C8 B (user 2026-12-11, CLEAR6): heroic has no move cost for the bots (they chase at any Static; "we
        // should ideally optimize movement, but we shouldn't restrict it"). Heroic never drains standing still, so a
        // melee bot held above 12 stood out of reach until a forced move (17-24% of melee time, DIAG-SKUM CLEAR6
        // lever 1). Normal keeps kMoveCostAbove. Bot guidance only.
        inline constexpr NH<bool> kMoveCostOn{ true, false };

        // A player's discharge at 20: the carrier takes 30% (heroic 50%) and Weakened. Normal: a bolt for 15% to every
        // other player within 8 yd of the carrier (Build spec row "At 20: 30% to the player, 15% within 8 yd").
        // Heroic: the bolt jumps from the carrier to the nearest player within 8 yd of the last, no limit, 25% on the
        // first and each jump 25% more than the last.
        inline constexpr NH<float> kDischargePct{ 30.f, 50.f };
        inline constexpr NH<float> kDischargeBoltPct{ 15.f, 25.f };
        inline constexpr NH<float> kDischargeBoltGrowth{ 1.f, 1.25f };
        float constexpr kDischargeBoltYd = 8.f;
        // His own discharge (dragged 20 yd, the Stampede excluded): 15% (heroic 25%) to every player, no Weakened (a
        // group failure). Rule 81 "group failures capped on normal": named switch, at most one each 15 s on normal.
        inline constexpr NH<float> kSkumDischargePct{ 15.f, 25.f };
        inline constexpr NH<std::uint32_t> kSkumDischargeGapMs{ 15000, 0 };
        float constexpr kSkumBoundingYd = 1.2f;         // VR: CDI 4203's model info 1.2 / 1.75 (his body's radius)

        // Stampede: first at 15 s, every 20 s, every 10 s under 25% (Cornered). A random player on the floor (tank
        // included, s7 #30 h); a 2.5 s Physical bar (InterruptFlags 0, never the kick's school); the lane 8 yd wide
        // from where he stands through the player toward the wall (s7 #19 A: clipped there; R-C9 A: at most
        // kLaneMaxYd), fixed at the bar's start; he charges out, stops at the lane's end (the impact), and runs back
        // down it to where he started. 40% (heroic 60%) and Weakened, once per pass. Named switches: his charge
        // speed, the stop at the end, the wall's inset (his 1.2 yd body and a margin) and the watchdog's slack.
        std::uint32_t constexpr kStampedeFirstMs = 15000;
        // R-C9 B (user 2026-12-11, CLEAR6): heroic 15 s to 20 s, the normal value (Stampede away time cost melee
        // 10-22% of their uptime, DIAG-SKUM CLEAR6 lever 2). Cornered (10 s under 25%) unchanged.
        inline constexpr NH<std::uint32_t> kStampedeEveryMs{ 20000, 20000 };
        std::uint32_t constexpr kCorneredEveryMs = 10000;
        float constexpr kCorneredBelowPct = 25.f;
        std::uint32_t constexpr kPawMs = 2500;
        static_assert(kPawMs >= kWarningFloorMs, "the paw meets the warning floor (rule 81)");
        float constexpr kLaneWidthYd = 8.f;
        inline constexpr NH<float> kStampedePct{ 40.f, 60.f };
        float constexpr kChargeSpeed = 18.f;            // yd/s
        std::uint32_t constexpr kWallPauseMs = 1000;
        float constexpr kLaneWallInsetYd = 2.f;
        float constexpr kLaneMinYd = 6.f;               // shorter than this: no lane (he stays and paws again later)
        // R-C9 A (user 2026-12-11, CLEAR6): the run stops at 15 yd even when the wall is farther (the room is 45 yd
        // across; CLEAR1-6 lanes ran a median 20.9 yd, 54 of 77 over 15); the stop counts as the impact (the two
        // stalactites still drop). PlanLane has one lane for both difficulties, so normal is capped too.
        float constexpr kLaneMaxYd = 15.f;
        static_assert(kLaneMaxYd > kLaneMinYd, "a capped lane is still a lane");
        std::uint32_t constexpr kRunSlackMs = 1500;     // a run that does not arrive is finished by a teleport
        std::uint32_t constexpr kBarRetryMs = 1000;     // a refused bar is retried (rule 15)

        // Sparking Pool: first at 5 s, every 10 s, a 4 yd circle under a random player on a 2 s marker: 20% (heroic
        // 50%) and Weakened, then 20 s at 5% (heroic 20%) a second, no Weakened. At most 2 live: a third ends the
        // oldest (the cadence holds when Charged shortens it).
        std::uint32_t constexpr kPoolFirstMs = 5000;
        std::uint32_t constexpr kPoolEveryMs = 10000;
        std::uint32_t constexpr kPoolWarnMs = 2000;
        static_assert(kPoolWarnMs >= kWarningFloorMs, "the pool meets the warning floor (rule 81)");
        float constexpr kPoolRadiusYd = 4.f;
        inline constexpr NH<float> kPoolPct{ 20.f, 50.f };
        inline constexpr NH<float> kPoolTickPct{ 5.f, 20.f };
        std::uint32_t constexpr kPoolLifeMs = 20000;
        std::uint32_t constexpr kPoolTickMs = 1000;
        std::uint32_t constexpr kPoolMaxLive = 2;

        // Chained Bolt (kept, ruling 41; s7 #28 A kickable): first at 8 s, every 12 s, a 1.8 s Nature cast at a random
        // player (tank included): 15% (heroic 30%), then jumps to the nearest player within 8 yd of the last struck,
        // at most 2 jumps (heroic no limit, each 25% more than the last). A registry Spread of 8 yd for the bots while
        // it casts. A kick stops it whole (the reward; heroic expected).
        std::uint32_t constexpr kBoltFirstMs = 8000;
        std::uint32_t constexpr kBoltEveryMs = 12000;
        std::uint32_t constexpr kBoltCastMs = 1800;
        static_assert(kBoltCastMs >= kWarningFloorMs, "the bolt meets the warning floor (rule 81)");
        float constexpr kBoltJumpYd = 8.f;
        inline constexpr NH<float> kBoltPct{ 15.f, 30.f };
        inline constexpr NH<std::uint32_t> kBoltMaxJumps{ 2, 0 };      // 0: no limit
        inline constexpr NH<float> kBoltGrowth{ 1.f, 1.25f };
        std::uint8_t constexpr kBoltKickPriority = 2;

        // Heroic Charged: each discharge (a player's or his own) gives him a stack, no cap: +5% damage and every
        // period 5% shorter a stack (compounding: 0.95 to the stacks, so it never reaches zero). Warnings and casts
        // keep their length (the floor of rule 81 holds). Technical floor (rule 48, logged): no period under 4 s.
        // R-C6 A (user 2026-12-10, CLEAR4): 10 to 5; at 10 a bot's own discharge hit it for 100% at 10 stacks, about
        // 80 s in (3 heroic wipes, tr-20261210-190958-2, -193136-3, -194442-4); at 5 that takes 20 stacks.
        float constexpr kChargedDamagePct = 5.f;
        float constexpr kChargedPeriodFactor = 0.95f;
        std::uint32_t constexpr kChargedPeriodFloorMs = 4000;

        // Heroic stalagmites: 3 at the pull (uniform on floor cells with 3 yd clear, 10 yd apart, 8 yd from him), each
        // holding 60 Static, draining 5 a second from everyone within 3 yd (him within 3 yd plus his body's radius);
        // spent at 0 or broken by a Stampede passing over it (the lane's half width plus his body's half length, 6
        // yd). Each wall impact drops two new ones (U6 B) at marked spots: a 2 s marker, 4 yd, 50% and Weakened; each
        // spot uniform over floor cells with 4 yd clear, 6 yd from the live and falling ones. Technical ceiling (rule
        // 48, logged): 10 live.
        std::uint32_t constexpr kStalagmitesAtPull = 3;
        std::uint32_t constexpr kStalactitesPerImpact = 2;      // U6 B (2026-12-09; was 1)
        float constexpr kStalagmiteHolds = 60.f;
        float constexpr kDrainYd = 3.f;
        float constexpr kDrainPerSec = 5.f;
        float constexpr kPullApartYd = 10.f;
        float constexpr kPullFromSkumYd = 8.f;
        float constexpr kNewApartYd = 6.f;
        float constexpr kBreakAlongYd = 6.f;            // half his 11.9 yd body (VR flag 22)
        // A stalagmite this close to where the run starts stands beside him, not in his way: the tank's park (a 4 yd
        // circle round one) broke on the run's first tick in 46 of 77 CLEAR1-6 stampedes (DIAG-SKUM CLEAR6 bug 1).
        float constexpr kBreakSkipStartYd = 5.f;
        std::uint32_t constexpr kStalactiteWarnMs = 2000;
        static_assert(kStalactiteWarnMs >= kWarningFloorMs, "the stalactite meets the warning floor (rule 81)");
        float constexpr kStalactiteYd = 4.f;
        float constexpr kStalactitePct = 50.f;
        float constexpr kStalactiteShowHeightYd = 6.f;  // the ceiling piece hangs this far over its marker
        std::uint32_t constexpr kStalagmiteCeiling = 10;
        // The drain trip (bots and the marker): a Stack on the nearest clean live stalagmite (TripSpotClean) for a
        // player above 12 Static, held until the meter is down to 2 (hysteresis, a named switch) or the stalagmite is
        // gone.
        std::uint32_t constexpr kTripStartAbove = kMoveCostAbove;
        // Heroic (no drain standing still): R-C3 C (user 2026-12-10, CLEAR2) bots start the trip above 4, not 12, and
        // R-C3 D only take a stalagmite within kDischargeAt - Static - kTripReachMarginYd yd (the walk itself charges
        // 1 a yard; CLEAR2 run 2: every trip from 13-16 Static discharged on the way). Bot guidance only.
        std::uint32_t constexpr kTripStartAboveHeroic = 4;
        float constexpr kTripReachMarginYd = 2.f;
        static_assert(kTripStartAboveHeroic < kTripStartAbove, "heroic trips start earlier (R-C3 C)");
        std::uint32_t constexpr kTripEndAtOrBelow = 2;
        std::uint32_t constexpr kTripCheckMs = 1000;
        std::uint32_t constexpr kTripStackWarnMs = 1000;
        std::uint32_t constexpr kTripStackLifeMs = 60000;
        // The park (bots): a tank-only ParkTogether circle 4 yd round the stalagmite nearest him (a safe-quarter one
        // while the floor warns or burns).
        float constexpr kParkYd = 4.f;
        std::uint32_t constexpr kParkLifeMs = 60000;
        // The park holds while its stalagmite lives (and, while the floor is on, stands in the safe quarter); another
        // takes it only when at least this much nearer him (DIAG-SKUM CLEAR6 bug 4: 23 re-parks for a nearer one).
        float constexpr kParkSwitchGainYd = 4.f;

        // Heroic Live Floor: first at 20 s, every 40 s; three of the room's four axis-aligned quarters (from the
        // room's center) light up on a 4 s warning and stay live 6 s: 60% and Weakened as they go live, then 30% a
        // second. The safe quarter is never the last one. No Stampede starts while the floor warns or burns, and the
        // floor waits for a Stampede that runs (the spec's timing rule both ways).
        std::uint32_t constexpr kFloorFirstMs = 20000;
        // R-C10 A (user 2026-12-11, CLEAR6): 30 s to 40 s. One value: the Live Floor is heroic only. The floor drove
        // 70% of player discharges and 48% of the boss drags in CLEAR1-6 (DIAG-SKUM CLEAR6 lever 3).
        std::uint32_t constexpr kFloorEveryMs = 40000;
        std::uint32_t constexpr kFloorWarnMs = 4000;
        static_assert(kFloorWarnMs >= kWarningFloorMs, "the floor meets the warning floor (rule 81)");
        std::uint32_t constexpr kFloorLiveMs = 6000;
        std::uint32_t constexpr kFloorTickMs = 1000;
        float constexpr kFloorPct = 60.f;
        float constexpr kFloorTickPct = 30.f;
        float constexpr kFloorMarginYd = 2.f;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Beats (RB-17: no beat starves another)
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // Heroic Charged: the damage multiplier (1 + 10% a stack) and a period shortened 5% a stack (compounding), never
    // under the technical floor (or the period itself when that is shorter).
    inline float ChargedMultiplier(std::uint32_t stacks)
    {
        return 1.f + float(stacks) * Tune::kChargedDamagePct / 100.f;
    }

    inline std::uint32_t ChargedPeriod(std::uint32_t periodMs, std::uint32_t stacks)
    {
        float const scaled = float(periodMs) * std::pow(Tune::kChargedPeriodFactor, float(stacks));
        std::uint32_t const floorMs = std::min(periodMs, Tune::kChargedPeriodFloorMs);
        return std::max(floorMs, std::uint32_t(std::lround(scaled)));
    }

    // True when the technical floor (not the 5% steps) set the period: logged once (rule 48).
    inline bool ChargedPeriodFloored(std::uint32_t periodMs, std::uint32_t stacks)
    {
        float const scaled = float(periodMs) * std::pow(Tune::kChargedPeriodFactor, float(stacks));
        return scaled < float(Tune::kChargedPeriodFloorMs) && periodMs > Tune::kChargedPeriodFloorMs;
    }

    // The Stampede's period now: Cornered under 25% (both difficulties), else 20 s; Charged on top.
    inline std::uint32_t StampedePeriod(bool heroic, float healthPct, std::uint32_t charged)
    {
        std::uint32_t const base = healthPct < Tune::kCorneredBelowPct ? Tune::kCorneredEveryMs
            : Tune::kStampedeEveryMs(heroic);
        return ChargedPeriod(base, charged);
    }

    // R-1-S m3: the first tick under 25% pulls a Stampede due later than one Cornered period in (both difficulties),
    // once; a nearer one stands.
    constexpr std::uint32_t CorneredDue(std::uint32_t due, std::uint32_t now, std::uint32_t corneredPeriod)
    {
        return std::min(due, now + corneredPeriod);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Static (DungeonKitStatic.h, the Electrocutioner's numbers): the rules by difficulty
    // ----------------------------------------------------------------------------------------------------------------
    inline DungeonKit::StaticMeter::Rules StaticRules(bool heroic)
    {
        return heroic ? DungeonKit::StaticMeter::NoDrainRules() : DungeonKit::StaticMeter::Rules{};
    }

    // The drain trip: starts above 12 (heroic: above 4, R-C3 C), ends at 2 or below (or when the stalagmite is gone).
    constexpr bool TripStarts(std::uint32_t shown, bool heroic = false)
    {
        return shown > (heroic ? Tune::kTripStartAboveHeroic : Tune::kTripStartAbove);
    }

    // R-C3 D (heroic): how far a trip may walk before the walk itself discharges (20 - Static - 2; <= 0: nowhere).
    constexpr float TripReachYd(std::uint32_t shown)
    {
        return DungeonKit::StaticMeter::Tune::kDischargeAt - float(shown) - Tune::kTripReachMarginYd;
    }

    constexpr bool TripEnds(std::uint32_t shown)
    {
        return shown <= Tune::kTripEndAtOrBelow;
    }

    // His own discharge on normal waits out the cap gap since the last one (0 on heroic: uncapped, rule 23).
    constexpr bool SkumDischargeAllowed(bool heroic, std::uint32_t now, std::uint32_t lastAt, bool anyBefore)
    {
        std::uint32_t const gap = heroic ? Tune::kSkumDischargeGapMs.heroic : Tune::kSkumDischargeGapMs.normal;
        return gap == 0 || !anyBefore || now >= lastAt + gap;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The room (WailingCavernsRework.h SkumArena: NM's 99% hull, z -71.5..-57.0) and its center (NM's 97% circle)
    // ----------------------------------------------------------------------------------------------------------------
    Vec2 constexpr kRoomCenter{ -281.2f, -311.8f };

    inline std::vector<Vec2> const& RoomPolygon()
    {
        static std::vector<Vec2> const poly = WailingCavernsRework::SkumArena().regions.front().polygon;
        return poly;
    }

    inline bool OnRoomFloor(Vec2 p, float z)
    {
        static DungeonKit::Arena const arena = WailingCavernsRework::SkumArena();
        return arena.Contains(p, z);
    }

    // The distance from `p` to the room polygon's nearest edge.
    inline float EdgeDistance(Vec2 p)
    {
        std::vector<Vec2> const& poly = RoomPolygon();
        float best = 1e9f;
        for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
            best = std::min(best, DungeonKit::SegmentDistance(poly[j], poly[i], p));
        return best;
    }

    // Rule 82: the room's 1 yd floor cells (cell centers) inside the polygon with `clearYd` to every edge, so a whole
    // shape of that radius fits. The engine half filters them by the vmap floor in the z band.
    inline std::vector<Vec2> FloorCells(float clearYd)
    {
        std::vector<Vec2> const& poly = RoomPolygon();
        float minX = poly.front().x;
        float maxX = minX;
        float minY = poly.front().y;
        float maxY = minY;
        for (Vec2 const& v : poly)
        {
            minX = std::min(minX, v.x);
            maxX = std::max(maxX, v.x);
            minY = std::min(minY, v.y);
            maxY = std::max(maxY, v.y);
        }
        std::vector<Vec2> cells;
        for (float x = std::floor(minX) + 0.5f; x < maxX; x += 1.f)
            for (float y = std::floor(minY) + 0.5f; y < maxY; y += 1.f)
            {
                Vec2 const c{ x, y };
                if (DungeonKit::PointInPolygon(std::span<Vec2 const>(poly), c) && EdgeDistance(c) >= clearYd)
                    cells.push_back(c);
            }
        return cells;
    }

    // One cell uniform over those `ok` accepts (RB-103: never "a random start, then the first that passes").
    // `randomIndex(n)` returns an index in [0, n).
    template <typename Ok, typename RandomIndex>
    std::optional<Vec2> PickCell(std::vector<Vec2> const& cells, Ok ok, RandomIndex randomIndex)
    {
        std::vector<std::size_t> passing;
        for (std::size_t i = 0; i < cells.size(); ++i)
            if (ok(cells[i]))
                passing.push_back(i);
        if (passing.empty())
            return std::nullopt;
        return cells[passing[randomIndex(passing.size()) % passing.size()]];
    }

    // True when `p` keeps `apartYd` from every point of `others`.
    inline bool ApartFromAll(Vec2 p, std::vector<Vec2> const& others, float apartYd)
    {
        for (Vec2 const& o : others)
            if (DungeonKit::Distance(p, o) < apartYd)
                return false;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Stampede: the lane (s7 #19 A, clipped at the wall)
    // ----------------------------------------------------------------------------------------------------------------
    struct Lane
    {
        Vec2 from;          // where he started (he returns here)
        Vec2 end;           // at the wall, `kLaneWallInsetYd` short of it
        float bearing = 0.f;
        float length = 0.f;
    };

    // The lane from `from` through `through` toward the room wall, at most kLaneMaxYd (R-C9 A). A target on his own
    // spot runs along `facing`. nullopt: no wall ahead (he stands off the polygon) or a run under kLaneMinYd.
    inline std::optional<Lane> PlanLane(Vec2 from, Vec2 through, float facing)
    {
        Lane lane;
        lane.from = from;
        lane.bearing = DungeonKit::Distance(from, through) < 0.5f ? facing : DungeonKit::BearingTo(from, through);
        std::optional<float> const hit = DungeonKit::RayToPolygonEdge(std::span<Vec2 const>(RoomPolygon()), from,
            lane.bearing);
        if (!hit)
            return std::nullopt;
        lane.length = std::min(*hit - Tune::kLaneWallInsetYd, Tune::kLaneMaxYd);
        if (lane.length < Tune::kLaneMinYd)
            return std::nullopt;
        lane.end = DungeonKit::Advance(from, lane.bearing, lane.length);
        return lane;
    }

    // A lane shortened to `maxYd` (the engine's vmap collision says the wall is nearer).
    inline Lane ClipLane(Lane lane, float maxYd)
    {
        if (maxYd < lane.length)
        {
            lane.length = std::max(0.f, maxYd);
            lane.end = DungeonKit::Advance(lane.from, lane.bearing, lane.length);
        }
        return lane;
    }

    // How far along the lane `p` is (0 at `from`) and how far off its axis.
    inline float AlongLane(Lane const& lane, Vec2 p)
    {
        return (p.x - lane.from.x) * std::cos(lane.bearing) + (p.y - lane.from.y) * std::sin(lane.bearing);
    }

    inline float OffLane(Lane const& lane, Vec2 p)
    {
        return std::fabs(-(p.x - lane.from.x) * std::sin(lane.bearing) + (p.y - lane.from.y) * std::cos(lane.bearing));
    }

    // Heroic: a stalagmite at `p` breaks when his body (at `skumAlong`) reaches it: inside the lane's half width and
    // within his body's half length ahead of his center, on either pass. One within kBreakSkipStartYd of the run's
    // start never breaks.
    inline bool BreaksStalagmite(Lane const& lane, Vec2 p, float skumAlong)
    {
        if (DungeonKit::Distance(lane.from, p) <= Tune::kBreakSkipStartYd)
            return false;

        if (OffLane(lane, p) > Tune::kLaneWidthYd / 2.f)
            return false;
        float const along = AlongLane(lane, p);
        if (along < -Tune::kBreakAlongYd || along > lane.length + Tune::kBreakAlongYd)
            return false;
        return std::fabs(along - skumAlong) <= Tune::kBreakAlongYd;
    }

    // The park's hysteresis: `currentYd` is the current park stalagmite's distance from him (nullopt: no park, its
    // stalagmite gone, or outside the safe quarter while the floor is on), `bestYd` the nearest eligible one's. True:
    // move the park.
    constexpr bool ParkSwitches(std::optional<float> currentYd, float bestYd)
    {
        return !currentYd || bestYd + Tune::kParkSwitchGainYd <= *currentYd;
    }

    // The time a run of `yd` takes at his charge speed.
    inline std::uint32_t RunMs(float yd)
    {
        return std::uint32_t(std::ceil(std::max(0.f, yd) / Tune::kChargeSpeed * 1000.f));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Chained Bolt and the discharge's bolt: the jumps (a copy of GnomerElectro::ChainOrder, this repository's)
    // ----------------------------------------------------------------------------------------------------------------
    struct ChainNode
    {
        std::uint64_t key = 0;
        Vec2 at;
    };

    // The struck order: `first`, then the nearest node not yet struck within `jumpYd` of the last one struck, until
    // none is in reach or `maxJumps` jumps (0: no limit). Ties go to the lower index.
    inline std::vector<std::size_t> ChainOrder(std::vector<ChainNode> const& nodes, std::size_t first, float jumpYd,
        std::uint32_t maxJumps)
    {
        std::vector<std::size_t> order;
        if (first >= nodes.size())
            return order;
        std::vector<bool> struck(nodes.size(), false);
        order.push_back(first);
        struck[first] = true;
        while (maxJumps == 0 || order.size() <= maxJumps)
        {
            Vec2 const from = nodes[order.back()].at;
            std::optional<std::size_t> next;
            float best = 0.f;
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                if (struck[i])
                    continue;
                float const d = DungeonKit::Distance(from, nodes[i].at);
                if (d > jumpYd)
                    continue;
                if (!next || d < best)
                {
                    next = i;
                    best = d;
                }
            }
            if (!next)
                break;
            struck[*next] = true;
            order.push_back(*next);
        }
        return order;
    }

    // Hit `index` of a chain: base x growth^index.
    inline float ChainHitPct(std::size_t index, float basePct, float growth)
    {
        return basePct * std::pow(growth, float(index));
    }

    // A player's discharge: who the bolt strikes besides the carrier (node `carrier`), with each one's percent before
    // Charged. Normal: every other node within 8 yd of the carrier at 15%. Heroic: the chain from the carrier, 8 yd
    // jumps, no limit, 25% x 1.25^(n - 1) on the n-th struck.
    struct BoltHit
    {
        std::size_t node;
        float pct;
    };

    inline std::vector<BoltHit> DischargeBolt(std::vector<ChainNode> const& nodes, std::size_t carrier, bool heroic)
    {
        std::vector<BoltHit> out;
        if (carrier >= nodes.size())
            return out;
        if (!heroic)
        {
            for (std::size_t i = 0; i < nodes.size(); ++i)
                if (i != carrier && DungeonKit::Distance(nodes[carrier].at, nodes[i].at) <= Tune::kDischargeBoltYd)
                    out.push_back({ i, Tune::kDischargeBoltPct.normal });
            return out;
        }
        std::vector<std::size_t> const order = ChainOrder(nodes, carrier, Tune::kDischargeBoltYd, 0);
        for (std::size_t n = 1; n < order.size(); ++n)
            out.push_back({ order[n], ChainHitPct(n - 1, Tune::kDischargeBoltPct.heroic,
                Tune::kDischargeBoltGrowth.heroic) });
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic stalagmites: the drain
    // ----------------------------------------------------------------------------------------------------------------

    // The index of the nearest point of `spots` within `reachYd` of `p` (nullopt: none).
    inline std::optional<std::size_t> NearestWithin(std::vector<Vec2> const& spots, Vec2 p, float reachYd)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < spots.size(); ++i)
        {
            float const d = DungeonKit::Distance(spots[i], p);
            if (d <= reachYd && (!best || d < bestD))
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic Live Floor: four axis-aligned quarters round the room's center (quarter q spans bearings q x 90 to
    // (q + 1) x 90 degrees; 0 is north, +x; 90 west, +y); three go live, one is safe
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kQuarters = 4;

    inline float QuarterBearing(std::uint32_t quarter)
    {
        return (float(quarter % kQuarters) * 90.f + 45.f) * DungeonKit::kPi / 180.f;
    }

    // The quarter holding `p` (the center itself reads as quarter 0).
    inline std::uint32_t QuarterOf(Vec2 p)
    {
        float const b = DungeonKit::BearingTo(kRoomCenter, p) * 180.f / DungeonKit::kPi;
        return std::min(kQuarters - 1, std::uint32_t(b / 90.f));
    }

    // The next safe quarter: uniform over the three that were not safe last time (`last` >= kQuarters: any of four).
    template <typename RandomIndex>
    std::uint32_t NextSafeQuarter(std::uint32_t last, RandomIndex randomIndex)
    {
        std::vector<std::uint32_t> options;
        for (std::uint32_t q = 0; q < kQuarters; ++q)
            if (q != last)
                options.push_back(q);
        return options[randomIndex(options.size()) % options.size()];
    }

    // The live cones' length: the room's farthest corner from the center plus a margin.
    inline float FloorConeLength()
    {
        float best = 0.f;
        for (Vec2 const& v : RoomPolygon())
            best = std::max(best, DungeonKit::Distance(kRoomCenter, v));
        return best + Tune::kFloorMarginYd;
    }

    // The floor's clock: Stampede and floor never overlap (the spec's timing rule).
    constexpr bool StampedeMayStart(bool floorWarningOrLive)
    {
        return !floorWarningOrLive;
    }

    constexpr bool FloorMayStart(bool stampedeRunning)
    {
        return !stampedeRunning;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic drain trips: the stalagmite a trip may take (CLEAR1-DIAG-SKUM, CP-11)
    // ----------------------------------------------------------------------------------------------------------------

    // What covers a stalagmite now.
    struct TripCovers
    {
        std::optional<std::uint32_t> safeQuarter;   // while the floor warns or burns: only this quarter is clean
        std::vector<Vec2> pools;                    // live and landing pools
        std::vector<Vec2> falling;                  // falling stalactite markers
        std::optional<Lane> lane;                   // the Stampede's lane while he paws or runs
    };

    // A stalagmite at `p` is clean: in the safe quarter while the floor is on, its drain circle clear of every pool
    // and stalactite marker, and outside the Stampede's lane widened by the drain's radius.
    inline bool TripSpotClean(Vec2 p, TripCovers const& covers)
    {
        if (covers.safeQuarter && QuarterOf(p) != *covers.safeQuarter)
            return false;

        for (Vec2 const& pool : covers.pools)
            if (DungeonKit::Distance(pool, p) <= Tune::kPoolRadiusYd + Tune::kDrainYd)
                return false;

        for (Vec2 const& marker : covers.falling)
            if (DungeonKit::Distance(marker, p) <= Tune::kStalactiteYd + Tune::kDrainYd)
                return false;

        if (covers.lane)
        {
            float const along = AlongLane(*covers.lane, p);
            if (OffLane(*covers.lane, p) <= Tune::kLaneWidthYd / 2.f + Tune::kDrainYd && along >= -Tune::kDrainYd
                && along <= covers.lane->length + Tune::kDrainYd)
                return false;
        }
        return true;
    }

    // The index of the nearest clean stalagmite of `spots` from `p` (nullopt: none is clean, so no trip Stack now).
    // maxYd (R-C3 D, heroic): a stalagmite farther than this is out of reach and skipped.
    inline std::optional<std::size_t> NearestClean(std::vector<Vec2> const& spots, Vec2 p, TripCovers const& covers,
        float maxYd = std::numeric_limits<float>::max())
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < spots.size(); ++i)
        {
            if (!TripSpotClean(spots[i], covers))
                continue;
            float const d = DungeonKit::Distance(spots[i], p);
            if (d > maxYd)
                continue;
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }
}

#endif
