/*
 * mod-dungeon-bosses, Razorfen Downs D6H: the hard mode The Long Cold (Amnennar, heroic only, human only) and the
 * Coldbringer's Phylactery 301590, pure half (no engine headers; tests/razorfen_downs_the_long_cold_test.cpp). Build
 * spec docs/dungeons/razorfen-downs-rework.md "Hard mode: The Long Cold" (S:909-972, 1024-1027; rulings 25-28), handoff
 * section 3.5 D6H digest, 3.6, 3.7, 3.8, 3.9 row 8, 3.11 P9, section 7 #12 A, #25 A, #27 A and section 10.
 *
 *   LC1 Cast Down        at 40 s of the fight, then 52 s after climb 1 ends (ruling 28; section 10 #55 B refined:
 *                        never mid-climb): his yell, 2 s, every living player is cast down the spiral to a landing
 *                        (KT-RFD's Climb): 1 (2398.0, 930.1, 42.2, 139 yd of ramp), then 2
 *                        (2349.2, 962.1, 42.3, 201 yd; the Phylactery's spot). He holds at the summit (D6's Hold: no
 *                        casts, melee or movement) and channels until the first player is back within 15 yd of him.
 *                        Section 7 #12 A: kLandingSeesAmnennar (the user's in-game sightline check, GM task (a)).
 *   LC2 Deepening Cold   on the climb, a stack 5 s after landing, then every 5 s, no cap (StackAmount 255): 1% of the
 *                        reference row a second and a 2% slow per stack (section 10 #58 B); a climber's stacks clear at
 *                        the summit.
 *   LC3 ramp storms      7 (climb 1) and 10 (climb 2) storms 5 yd across (section 7 #25 A: radius 2.5), each drifting
 *                        wall to wall at one station of the ramp proper (re-spaced: every station keeps a 5.5 yd
 *                        lane; kClimb1Stations, kClimb2Stations), 12% a second and a 30% slow cast per player (gear
 *                        HM-Q1 A: Longclimb Greaves cut per-unit slows).
 *   LC4 ramp spectres    3 and 5 (2 of the 5 shadow) walk down the ramp toward the group; each glows 2 s every 12 s,
 *                        then novas: 10 yd, 50% (D6's SpectreNova: Frozen, or Shadow Nova and Grave Rot); no Ice
 *                        Lance on the ramp.
 *   LC5 the summit       D6's heroic runs on (the spectre trickle through both climbs, the storms drift); Death and
 *                        Decay never fades (ruling 27: Numbers().decayLifeMs = 0), but at most 3 live and at most 4
 *                        drifting storms (the oldest ends; user ruling STAGE-D6H Q1 D; heroic's storm cap is 4 too,
 *                        section 10 #49 B). Health 400,000 (the same ruling). Every value at least heroic
 *                        (LongColdNumbers, NumbersAtLeast, CapsAtLeastHeroic).
 *   Phylactery           heroic, before his pull, human users only (rule 34), a confirm; a second use undoes it;
 *                        refused while a hostile lives within 12 yd of either landing (section 7 #27 A).
 *
 * Spells kSpellsLongCold (221980-222079), declared in apps/dbc-tools source/npcs/razorfen_downs/amnennar_hard_mode.py.
 * Creatures 301992 (ramp storm) and 301995 (the Phylactery's glow); the ramp spectres are D6's Frost Spectre 8585.
 * Frame as RazorfenDownsRework.h: +x north, +y west. Ramp numbers are the NAVMESH report's section 5.8 walk (2 yd rows,
 * `[navmesh estimate]`): real width = mesh width + 2.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_THE_LONG_COLD_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_THE_LONG_COLD_LOGIC_H

#include "AmnennarLogic.h"
#include "RazorfenDownsClimbLogic.h"
#include "RazorfenDownsRework.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace TheLongCold
{
    using RazorfenDownsRework::Point3;
    using RazorfenDownsRework::Vec2;

    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsLongCold;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsLongCold;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_AMNENNAR;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_AMNENNAR;
    inline constexpr char kKey[] = "longcold";              // the log key and `.dbtest rfd longcold`
    inline constexpr std::uint32_t kPhylacteryEntry = RazorfenDownsRework::GO_COLDBRINGERS_PHYLACTERY;
    inline constexpr char kPhylacteryKey[] = "phylactery";   // `.dbtest rfd phylactery`

    // ----------------------------------------------------------------------------------------------------------------
    // Section 7 #12 A: the landing sightline. The user's in-game check (GM-TASKS (a)) is not answered yet; both
    // branches are built and tested. false (default): he stays targetable through every climb ("not immune, only out
    // of reach"). true: a landing sees him, so he cannot be targeted while no player is within 15 yd of him (KT-RFD's
    // Climb `untargetableWhileOut`). The orchestrator flips this one constant when the answer comes.
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr bool kLandingSeesAmnennar = false;

    constexpr bool UntargetableWhileOut(bool landingSees)
    {
        return landingSees;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (kCreaturesLongCold 301992-301995; amnennar_hard_mode.py)
    // ----------------------------------------------------------------------------------------------------------------
    enum TheLongColdCreatures : std::uint32_t
    {
        NPC_RAMP_STORM      = RazorfenDownsRework::NPC_RAMP_STORM,          // 301992 LC3 the storm's stalker
        NPC_PHYLACTERY_GLOW = RazorfenDownsRework::NPC_PHYLACTERY_GLOW_STALKER, // 301995 the armed Phylactery's glow
        NPC_RAMP_SPECTRE    = RazorfenDownsRework::NPC_FROST_SPECTRE,       // LC4: D6's Frost Spectre 8585
    };
    // 301993 (ramp spectre) and 301994 (landing stalker 1) stay reserved, undeclared: the ramp spectres are 8585.
    static_assert(NPC_RAMP_STORM == 301992 && NPC_PHYLACTERY_GLOW == 301995);
    static_assert(RazorfenDownsRework::kCreaturesLongCold.Contains(NPC_RAMP_STORM));
    static_assert(RazorfenDownsRework::kCreaturesLongCold.Contains(NPC_PHYLACTERY_GLOW));

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (amnennar_hard_mode.py names the same ids at the same offsets; lib/test_razorfen_downs_the_long_cold.py
    // pins both)
    // ----------------------------------------------------------------------------------------------------------------
    enum TheLongColdSpells : std::uint32_t
    {
        SPELL_CAST_DOWN         = kSpellSlice.first + 0,    // LC1 the look on each player at the cast-down
        SPELL_DEEPENING_COLD    = kSpellSlice.first + 1,    // LC2 the stack: a 2% slow each (StackAmount 255)
        SPELL_COLD_HIT          = kSpellSlice.first + 2,    // LC2 its second's tick: resolve copy (Frost)
        SPELL_RAMP_STORM_LOOK   = kSpellSlice.first + 3,    // LC3 the storm on its stalker (look)
        SPELL_RAMP_STORM_HIT    = kSpellSlice.first + 4,    // LC3 the storm's tick: resolve copy (Frost)
        SPELL_RAMP_STORM_CHILL  = kSpellSlice.first + 5,    // LC3 its 30% slow, per player (the tick's rider)
        SPELL_COLD_CHANNEL      = kSpellSlice.first + 6,    // LC1 his channel while out of reach (look)
        SPELL_PHYLACTERY_GLOW   = kSpellSlice.first + 7,    // the armed Phylactery's glow on its stalker (look)
    };
    inline constexpr std::uint32_t kSpellsUsed = 8;
    static_assert(SPELL_PHYLACTERY_GLOW <= kSpellSlice.last);
    static_assert(kSpellSlice.first + kSpellsUsed - 1 == SPELL_PHYLACTERY_GLOW);

    // ----------------------------------------------------------------------------------------------------------------
    // Tags (G1's drill row 8, BM src/MechanicDrill.h "Razorfen Downs shapes": the same numbers for the same mechanics;
    // 1174 and up are live-only)
    // ----------------------------------------------------------------------------------------------------------------
    enum TheLongColdTags : std::uint32_t
    {
        TAG_RAMP_STORM          = kTagBlock.first + 0,      // 1170 a ramp storm (5 yd across, 12%/s)
        TAG_RAMP_NOVA           = kTagBlock.first + 1,      // 1171 a ramp spectre's Frost Nova (10 yd, 50%)
        TAG_RAMP_SHADOW_NOVA    = kTagBlock.first + 2,      // 1172 a shadow ramp spectre's Shadow Nova
        TAG_STRAGGLER           = kTagBlock.first + 3,      // 1173 drill only: a straggler on the climb (no live use)
        TAG_DEEPENING_COLD      = kTagBlock.first + 4,      // 1174 live-only: Deepening Cold's second's tick
    };
    static_assert(TAG_RAMP_STORM == 1170 && TAG_DEEPENING_COLD == 1174 && TAG_DEEPENING_COLD <= kTagBlock.last);

    // creature_text groups of 7358 (AmnennarLogic.h gives D6H 10-19; D6H's rev rev_the_long_cold_razorfen_downs.sql).
    enum TheLongColdTexts : std::uint8_t
    {
        YELL_ARMED          = 10,   // the Phylactery cracked: his soul rushes up the hill into him
        YELL_CAST_DOWN_1    = 11,   // the first Cast Down
        YELL_CAST_DOWN_2    = 12,   // the second Cast Down
        EMOTE_RESUME        = 13,   // the first player back in reach: he turns on them
    };
    static_assert(YELL_ARMED >= Amnennar::kTextGroupHardModeFirst && EMOTE_RESUME <= Amnennar::kTextGroupHardModeLast);

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24: every percent and cadence here; damage is a percent of the heroic reference row)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        // User ruling STAGE-D6H Q1 D (HANDOFF section 10): 560,000 -> about 400,000. The value lives here (F-1e);
        // RazorfenDownsRework::Health::kLongCold is the S0 header's copy (an F-1a request).
        inline constexpr std::uint32_t kHealth = 400000;

        // LC5 the summit's caps (the same ruling): the live Death and Decays at 3 and the drifting storms at 4, the
        // oldest ending when a new one comes; a cap below the heroic's own peak at its kill is raised to that peak
        // (the hard mode at least heroic on every value): Death and Decay heroic peak 1 (3 stands); drifting storms
        // heroic peak 4 under heroic's own cap of 4 (section 10 #49 B; uncapped it would be 5), so 4 stands.
        inline constexpr std::uint32_t kDecayCapRuled = 3;
        inline constexpr std::uint32_t kStormCapRuled = 4;
        inline constexpr std::uint32_t kMaxLiveDecays = kDecayCapRuled > Amnennar::HeroicPeakLiveDecays()
            ? kDecayCapRuled : Amnennar::HeroicPeakLiveDecays();
        inline constexpr std::uint32_t kMaxDriftingStorms = kStormCapRuled > Amnennar::HeroicPeakDriftingStorms()
            ? kStormCapRuled : Amnennar::HeroicPeakDriftingStorms();

        // LC1 Cast Down (ruling 28: timers, not health marks; on the fight's clock, AmnennarFight::ClockMs). The first
        // at 40 s. Section 10 #55 B, refined (user round 5): the second comes a fixed delay after climb 1 ends (every
        // climber arrived, died or left, or the kClimbMaxMs safety), never while a climb runs. 52 s is the clean-climb
        // gap: a clean climb 1 ends at 63 s (40 + 2 s warning + 21 s), and 63 + 52 = 115 s, the spec's old mark.
        inline constexpr std::uint32_t kCastDown1AtMs = 40000;
        inline constexpr std::uint32_t kCastDown2AfterClimb1Ms = 52000;
        inline constexpr std::uint32_t kCastDownWarnMs = 2000;      // the yell, then 2 s
        inline constexpr float kReachYd = 15.f;                     // he resumes on the first player this close
        inline constexpr std::uint32_t kClimbMaxMs = 90000;         // a safety (KT-RFD Q1): the climb ends
        inline constexpr std::uint32_t kPetCatchUpYd = 0;           // pets land on their owner (rule 110)

        // LC2 Deepening Cold
        inline constexpr std::uint32_t kColdFirstStackMs = 5000;
        inline constexpr std::uint32_t kColdStackEveryMs = 5000;
        inline constexpr float kColdPctPerStack = 1.f;              // a second, per stack
        inline constexpr std::uint32_t kColdSlowPctPerStack = 2;    // section 10 #58 B (was 3)
        inline constexpr std::uint32_t kColdTickMs = 1000;
        inline constexpr std::uint32_t kColdStackAmount = 255;      // "no cap": the aura's ceiling (uint8)
        inline constexpr std::uint32_t kColdAuraMs = 30000;         // refreshed by every stack; the climb clears it

        // LC3 ramp storms (section 7 #25 A)
        inline constexpr float kRampStormRadiusYd = 2.5f;           // 5 yd across
        inline constexpr float kRampStormPct = 12.f;                // a second (the heroic storm's)
        inline constexpr std::uint32_t kRampStormTickMs = 1000;
        inline constexpr std::uint32_t kRampStormSlowPct = 30;
        inline constexpr std::uint32_t kRampStormSlowMs = 1500;     // the rider outlasts one tick
        inline constexpr float kRampStormSpeed = 2.5f;              // wall to wall at walking pace
        inline constexpr float kRampStormInsetYd = 1.5f;            // the chord's ends off the mesh edge: the storm's
                                                                    // edge reaches the real wall (mesh + 1 yd)
        inline constexpr float kRampStormZToleranceYd = 2.5f;       // the ramp only (the summit is 3+ yd above)
        inline constexpr float kLaneMinYd = 5.5f;                   // section 7 #25 A: every station keeps this lane
        inline constexpr float kStationWindowYd = 3.f;              // a station's width: the narrowest within +-3 yd
        inline constexpr std::uint32_t kRampStormWarnMs = 2000;     // spawned at the yell: live as the group lands

        // LC4 ramp spectres
        inline constexpr float kRampNovaYd = 10.f;
        inline constexpr float kRampNovaPct = 50.f;
        inline constexpr float kRampSpectreSpeed = 2.5f;
        inline constexpr std::uint32_t kRampGlowPeriodMs = 12000;
        inline constexpr std::uint32_t kRampGlowMs = 2000;
        inline constexpr std::uint32_t kRampFirstGlowMs = 3000;     // the lowest spectre's first glow after the yell
        inline constexpr std::uint32_t kRampGlowStepMs = 4000;      // each higher spectre 4 s later (they meet the
                                                                    // group in turn)

        // The Phylactery (section 7 #27 A)
        inline constexpr float kLandingClearYd = 12.f;
        inline constexpr float kLandingClearZYd = 6.f;
        inline constexpr std::uint32_t kPhylacteryPollMs = 2000;

        static_assert(kCastDownWarnMs >= kWarnFloorMs && kRampGlowMs >= kWarnFloorMs);
        static_assert(kRampStormWarnMs >= kWarnFloorMs);
        static_assert(kCastDown2AfterClimb1Ms >= kCastDownWarnMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LC5 every value at least heroic (section 3.7, memory rule)
    // ----------------------------------------------------------------------------------------------------------------
    // The summit's numbers for a Long Cold pull: the heroic's, raised (Death and Decay never fades, ruling 27), with
    // the ruled caps (never below the heroic's peaks).
    constexpr Amnennar::AmnennarNumbers LongColdNumbers(Amnennar::AmnennarNumbers base)
    {
        Amnennar::AmnennarNumbers const heroic = Amnennar::NumbersFor(true);
        Amnennar::AmnennarNumbers n = Amnennar::NumbersAtLeast(base, heroic) ? base : heroic;
        n.decayLifeMs = 0;
        n.maxLiveDecays = Tune::kMaxLiveDecays;
        n.maxDriftingStorms = Tune::kMaxDriftingStorms;
        return n;
    }
    static_assert(Amnennar::NumbersAtLeast(LongColdNumbers(Amnennar::NumbersFor(true)), Amnennar::NumbersFor(true)));
    static_assert(Amnennar::CapsAtLeastHeroic(LongColdNumbers(Amnennar::NumbersFor(true))));
    static_assert(LongColdNumbers(Amnennar::NumbersFor(true)).decayLifeMs == 0);
    static_assert(Tune::kMaxLiveDecays >= Tune::kDecayCapRuled && Tune::kMaxDriftingStorms >= Tune::kStormCapRuled);
    static_assert(Tune::kHealth >= RazorfenDownsRework::Health::kAmnennar.heroic);
    static_assert(Tune::kRampStormPct >= Amnennar::Tune::kStormPct.heroic);
    static_assert(Tune::kRampStormSlowPct >= Amnennar::Tune::kStormSlowPct);
    static_assert(Tune::kRampNovaYd >= Amnennar::Tune::kNovaYd.heroic);
    static_assert(Tune::kRampNovaPct >= Amnennar::Tune::kNovaPct.heroic);

    // The ramp's nova percent: the ramp's own, or the summit's if the pull raised it.
    constexpr float RampNovaPct(Amnennar::AmnennarNumbers const& n, bool shadow)
    {
        float const summit = shadow ? n.shadowNovaPct : n.novaPct;
        return summit > Tune::kRampNovaPct ? summit : Tune::kRampNovaPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LC1 the climbs
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::size_t kClimbs = 2;

    // Climb 1 has not ended (CastDownDue's `climb1EndMs` until the climb's onEnd).
    inline constexpr std::uint64_t kClimbNotEnded = ~std::uint64_t(0);

    // Which Cast Down is due at `clockMs` (the fight's clock) when `done` have run and climb 1 ended at `climb1EndMs`
    // (kClimbNotEnded: still running, or not begun): its index, or kClimbs for none. The caller never asks while a
    // climb runs (section 10 #55 B: no cut).
    constexpr std::size_t CastDownDue(std::uint64_t clockMs, std::size_t done, std::uint64_t climb1EndMs)
    {
        if (done == 0)
            return clockMs >= Tune::kCastDown1AtMs ? 0 : kClimbs;
        if (done == 1 && climb1EndMs != kClimbNotEnded && clockMs >= climb1EndMs + Tune::kCastDown2AfterClimb1Ms)
            return 1;
        return kClimbs;
    }

    constexpr Point3 LandingOf(std::size_t climb)
    {
        return climb == 0 ? RazorfenDownsRework::kLanding1 : RazorfenDownsRework::kLanding2;
    }

    // KT-RFD's ClimbTuning for a Long Cold climb.
    constexpr RazorfenDownsKit::ClimbTuning ClimbTuningFor()
    {
        RazorfenDownsKit::ClimbTuning t;
        t.warnMs = Tune::kCastDownWarnMs;
        t.firstStackMs = Tune::kColdFirstStackMs;
        t.stackEveryMs = Tune::kColdStackEveryMs;
        t.reachYd = Tune::kReachYd;
        t.maxMs = Tune::kClimbMaxMs;
        return t;
    }

    // LC2: the cold a climber takes over `seconds` on the ramp (percent of the reference row), the convention the
    // engine ticks: the tick at second t counts the stacks gained before it (the spec: a clean first climb of 21 s
    // costs 34%, 28 s 65%; a clean second of 31 s 81%, 40 s 140%).
    constexpr float ColdCostPct(std::uint32_t seconds)
    {
        float total = 0.f;
        std::uint32_t const every = Tune::kColdStackEveryMs / 1000;
        std::uint32_t const first = Tune::kColdFirstStackMs / 1000;
        for (std::uint32_t t = 1; t <= seconds; ++t)
        {
            std::uint32_t const stacks = t > first ? (t - 1 - first) / every + 1 : 0;
            total += Tune::kColdPctPerStack * float(stacks);
        }
        return total;
    }

    // The slow of `stacks` Deepening Cold stacks (percent; the engine applies the strongest slow, not their sum).
    constexpr std::uint32_t ColdSlowPct(std::uint32_t stacks)
    {
        return stacks * Tune::kColdSlowPctPerStack;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LC3 the storm stations (section 7 #25 A): along each climb's walk (s = yd from the landing), on the ramp proper
    // (climb 1 to s 110, climb 2 to s 172: the summit room begins there), spaced 14-20 yd (climb 2's first pair 12
    // yd: its first station moved from s 10 to s 16, clear of landing 2, section 10 #61 B; that pair's chords stay
    // 10.6 yd apart), never inside the narrow stretches (climb 1 s 33-45, climb 2 s 95-107 and the corner at s
    // 70-72). Each storm drifts on the chord across the ramp at its station: `bearing` is the chord's direction from
    // the walk point (radians), `leftYd` the mesh floor that way and `rightYd` the other way; `widthYd` the narrowest
    // real width within +-3 yd (the lane math's W). The storms drift on these pinned chords; `.dbtest rfd longcold
    // stations` compares each with a live wall ray. Climb 2's s 16 row comes from the NAVMESH scripts' own
    // `spiral.stations` walk (2 yd rows; its bearing from the s 10 and s 22 rows), the method of every other row.
    // ----------------------------------------------------------------------------------------------------------------
    struct Station
    {
        float s;
        Point3 at;
        float bearing;
        float leftYd;
        float rightYd;
        float widthYd;
    };

    inline constexpr std::array<Station, 7> kClimb1Stations{ {
        {  10.f, { 2407.74f, 932.62f, 43.71f }, 2.034f,  2.5f, 14.5f, 18.0f },
        {  28.f, { 2419.23f, 945.23f, 46.41f }, 2.527f,  1.0f, 10.5f, 12.0f },
        {  48.f, { 2424.12f, 963.75f, 46.97f }, 3.055f,  0.5f,  9.0f, 11.0f },
        {  64.f, { 2424.50f, 979.42f, 49.42f }, 3.227f,  2.0f, 18.0f, 19.5f },
        {  80.f, { 2419.03f, 990.50f, 50.66f }, 4.577f,  2.5f, 18.5f, 17.5f },
        {  94.f, { 2405.16f, 990.50f, 52.47f }, 4.712f,  1.0f, 10.0f, 13.0f },
        { 108.f, { 2392.50f, 988.49f, 53.51f }, 5.823f,  0.5f, 24.5f, 22.0f },
    } };

    inline constexpr std::array<Station, 10> kClimb2Stations{ {
        {  16.f, { 2354.45f, 951.55f, 42.12f }, 0.830f,  6.5f,  9.5f, 15.0f },     // section 10 #61 B (was s 10)
        {  28.f, { 2364.34f, 945.08f, 41.94f }, 1.070f,  8.5f,  9.5f, 16.0f },
        {  46.f, { 2380.23f, 937.50f, 43.91f }, 1.408f,  1.0f, 13.5f, 14.5f },
        {  62.f, { 2396.17f, 937.47f, 44.04f }, 1.532f,  3.0f, 20.5f, 25.5f },
        {  78.f, { 2411.51f, 934.51f, 44.55f }, 1.959f,  0.0f, 14.5f, 16.5f },
        {  92.f, { 2419.44f, 945.44f, 46.41f }, 2.534f,  1.0f, 10.0f, 12.0f },
        { 110.f, { 2423.50f, 962.21f, 46.73f }, 3.056f,  0.0f,  8.5f, 10.5f },
        { 126.f, { 2424.50f, 977.73f, 49.42f }, 3.225f,  1.5f, 17.5f, 16.5f },
        { 142.f, { 2420.72f, 990.50f, 50.46f }, 4.371f,  3.0f, 12.5f, 17.0f },
        { 158.f, { 2404.85f, 990.50f, 52.50f }, 4.712f,  1.0f, 10.0f, 13.0f },
    } };

    inline constexpr float kClimb1RampEndYd = 110.f;

    // The climb's arrival region (R-1-C n-3): AmnennarArena()'s box with its south edge at y 988.0, not 989.2. At
    // climb 1's s 88-104 the ramp's inner edge reaches y about 988.5 at z 52.0-53.2 (NAVMESH 5.8), inside the room's
    // box; the room's own mesh ends at y 988.2 (NAVMESH 5.7), so a climber counts as arrived only inside the room.
    inline constexpr float kArrivalYMax = 988.f;

    inline RazorfenDownsRework::Arena ArrivalArena()
    {
        return RazorfenDownsRework::Arena(RazorfenDownsRework::Box(2369.8f, 2423.2f, 939.2f, kArrivalYMax, 51.8f,
            69.3f));
    }
    inline constexpr float kClimb2RampEndYd = 172.f;

    // The lane a station keeps while its storm hugs one wall (section 7 #25 A: W - 5).
    constexpr float LaneAtWallYd(Station const& st)
    {
        return st.widthYd - 2.f * Tune::kRampStormRadiusYd;
    }

    struct Chord
    {
        Vec2 a;     // the `bearing` end
        Vec2 b;     // the other end
    };

    // The pinned chord: each end kRampStormInsetYd off the mesh edge.
    inline Chord PinnedChord(Station const& st)
    {
        float const c = std::cos(st.bearing);
        float const s = std::sin(st.bearing);
        float const left = st.leftYd - Tune::kRampStormInsetYd;
        float const right = st.rightYd - Tune::kRampStormInsetYd;
        return { { st.at.x + c * left, st.at.y + s * left }, { st.at.x - c * right, st.at.y - s * right } };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LC4 the ramp spectres: each walks the climb's walk back down (the 8 yd points from its start to s 8) and holds
    // there; starts (s) and kinds per climb (spec: 3 frost; 5 with 2 shadow).
    // ----------------------------------------------------------------------------------------------------------------
    struct WalkPoint
    {
        float s;
        Point3 at;
    };

    inline constexpr std::array<WalkPoint, 18> kClimb1Walk{ {
        {   0.f, { 2398.50f, 930.50f, 42.78f } }, {   8.f, { 2405.97f, 931.73f, 43.41f } },
        {  16.f, { 2412.50f, 935.50f, 45.50f } }, {  24.f, { 2416.73f, 942.12f, 46.20f } },
        {  32.f, { 2421.48f, 948.46f, 46.47f } }, {  40.f, { 2423.50f, 955.95f, 46.16f } },
        {  48.f, { 2424.12f, 963.75f, 46.97f } }, {  56.f, { 2424.50f, 971.48f, 48.61f } },
        {  64.f, { 2424.50f, 979.42f, 49.42f } }, {  72.f, { 2423.50f, 987.10f, 49.43f } },
        {  80.f, { 2419.03f, 990.50f, 50.66f } }, {  88.f, { 2411.11f, 990.50f, 51.70f } },
        {  96.f, { 2403.17f, 990.50f, 52.67f } }, { 104.f, { 2395.20f, 990.50f, 53.25f } },
        { 112.f, { 2392.98f, 985.54f, 55.82f } }, { 120.f, { 2396.47f, 978.38f, 56.17f } },
        { 128.f, { 2399.80f, 971.10f, 56.18f } }, { 136.f, { 2402.44f, 963.58f, 55.60f } },
    } };

    inline constexpr std::array<WalkPoint, 26> kClimb2Walk{ {
        {   0.f, { 2349.50f, 962.50f, 42.98f } }, {   8.f, { 2348.84f, 957.16f, 43.09f } },
        {  16.f, { 2354.45f, 951.55f, 42.12f } }, {  24.f, { 2360.77f, 946.87f, 41.68f } },
        {  32.f, { 2367.64f, 942.93f, 42.14f } }, {  40.f, { 2374.73f, 939.39f, 43.18f } },
        {  48.f, { 2382.22f, 937.50f, 44.16f } }, {  56.f, { 2390.19f, 937.50f, 43.58f } },
        {  64.f, { 2398.16f, 937.39f, 44.20f } }, {  72.f, { 2405.89f, 935.81f, 44.41f } },
        {  80.f, { 2412.63f, 935.76f, 45.58f } }, {  88.f, { 2416.91f, 942.37f, 46.23f } },
        {  96.f, { 2421.62f, 948.74f, 46.47f } }, { 104.f, { 2423.50f, 956.25f, 46.17f } },
        { 112.f, { 2424.26f, 964.02f, 47.02f } }, { 120.f, { 2424.50f, 971.78f, 48.64f } },
        { 128.f, { 2424.50f, 979.73f, 49.42f } }, { 136.f, { 2423.50f, 987.40f, 49.48f } },
        { 144.f, { 2418.73f, 990.50f, 50.70f } }, { 152.f, { 2410.81f, 990.50f, 51.76f } },
        { 160.f, { 2402.86f, 990.50f, 52.70f } }, { 168.f, { 2394.89f, 990.50f, 53.22f } },
        { 176.f, { 2393.11f, 985.27f, 55.89f } }, { 184.f, { 2396.60f, 978.10f, 56.17f } },
        { 192.f, { 2399.93f, 970.83f, 56.18f } }, { 200.f, { 2402.54f, 963.29f, 55.58f } },
    } };

    inline constexpr float kSpectreHoldYd = 8.f;    // the walk down ends here (s), 8 yd above the landing

    struct SpectreStart
    {
        float s;
        bool shadow;
    };

    inline constexpr std::array<SpectreStart, 3> kClimb1Spectres{ { { 40.f, false }, { 72.f, false },
        { 104.f, false } } };
    inline constexpr std::array<SpectreStart, 5> kClimb2Spectres{ { { 32.f, false }, { 64.f, true }, { 96.f, false },
        { 128.f, true }, { 160.f, false } } };

    // The first glow of spectre `index` (0 = the lowest): they meet the climbing group one after another.
    constexpr std::uint32_t FirstGlowMs(std::size_t index)
    {
        return Tune::kRampFirstGlowMs + std::uint32_t(index) * Tune::kRampGlowStepMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' bounds on the ramp (rule 14, RB-80: the spiral's open edge): the climbs' walks lie in this circle and
    // z band; a spot over the edge falls to the level below (z 26-39) and is out.
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr Vec2 kRampBoundsCenter{ 2386.f, 960.f };
    inline constexpr float kRampBoundsRadiusYd = 61.f;    // the turns' wide corners reach 59 yd out
    inline constexpr float kRampZMin = 40.f;
    inline constexpr float kRampZMax = 57.5f;

    constexpr bool InRampBounds(Point3 p)
    {
        float const dx = p.x - kRampBoundsCenter.x;
        float const dy = p.y - kRampBoundsCenter.y;
        return dx * dx + dy * dy <= kRampBoundsRadiusYd * kRampBoundsRadiusYd && p.z >= kRampZMin && p.z <= kRampZMax;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Coldbringer's Phylactery (rule 120, section 7 #27 A)
    // ----------------------------------------------------------------------------------------------------------------
    // A unit at `p` stands within the clear radius of either landing (2D, the same level).
    constexpr bool NearLanding(Point3 p)
    {
        for (std::size_t i = 0; i < kClimbs; ++i)
        {
            Point3 const l = LandingOf(i);
            float const dx = p.x - l.x;
            float const dy = p.y - l.y;
            float const dz = p.z > l.z ? p.z - l.z : l.z - p.z;
            if (dx * dx + dy * dy <= Tune::kLandingClearYd * Tune::kLandingClearYd && dz <= Tune::kLandingClearZYd)
                return true;
        }
        return false;
    }

    enum class Refusal : std::uint8_t
    {
        None = 0,
        Bot,        // rule 34 as substituted: bots never use the Phylactery (no menu, no line)
        Dead,
        InCombat,
        Closed,     // not heroic, or Amnennar fighting or dead (the instance's PhylacteryOpen)
        Hostiles,   // section 7 #27 A: arming only, a hostile within 12 yd of a landing
    };

    // `arming`: the use would arm (an undo is never refused for the landings).
    constexpr Refusal RefusalFor(bool bot, bool alive, bool inCombat, bool open, bool arming, std::uint32_t hostiles)
    {
        if (bot)
            return Refusal::Bot;
        if (!alive)
            return Refusal::Dead;
        if (inCombat)
            return Refusal::InCombat;
        if (!open)
            return Refusal::Closed;
        if (arming && hostiles)
            return Refusal::Hostiles;
        return Refusal::None;
    }

    constexpr char const* RefusalNotice(Refusal r)
    {
        switch (r)
        {
            case Refusal::Dead:
                return "The Phylactery does not answer the dead.";
            case Refusal::InCombat:
                return "The Phylactery will not answer while you fight.";
            case Refusal::Closed:
                return "The Phylactery lies inert. It wakes on heroic, until Amnennar is fought.";
            case Refusal::Hostiles:
                return "The dead still stand where the Coldbringer will cast you down the spiral. Clear both landings "
                    "before you crack the Phylactery.";
            default:
                return "";
        }
    }

    // The gossip: code options with a confirm box over an npc_text page (D6H's rev; 900190 and 900191 are the
    // build's high end of 900127+, clear of Q's and D1's).
    inline constexpr std::uint32_t kPhylacteryTextOpen = 900190;
    inline constexpr std::uint32_t kPhylacteryTextArmed = 900191;
    inline constexpr std::uint32_t kActionArm = 1;
    inline constexpr std::uint32_t kActionUndo = 2;
    inline constexpr char kOptionArm[] = "Crack the Phylactery.";
    inline constexpr char kOptionUndo[] = "Seal the Phylactery.";
    inline constexpr char kConfirmArm[] = "Crack the Phylactery? Amnennar's soul returns to him and he fights The Long "
        "Cold: the hard mode, harder and with better loot. Use the Phylactery again before his pull to undo it.";
    inline constexpr char kConfirmUndo[] = "Seal the Phylactery? Amnennar is fought as his plain heroic.";
    inline constexpr char kArmedLine[] = "The Coldbringer's Phylactery cracks, and its cold rushes up the hill to its "
        "master: The Long Cold (hard mode).";
    inline constexpr char kUndoneLine[] = "The Phylactery seals itself. Amnennar is fought as his plain heroic.";

    constexpr std::uint32_t ActionFor(bool armed)
    {
        return armed ? kActionUndo : kActionArm;
    }

    constexpr std::uint32_t WantedFor(std::uint32_t action)
    {
        return action == kActionArm ? 1u : 0u;
    }

    // The armed Phylactery's glow: the hard mode will be pulled (heroic with the flag) and he is not DONE.
    constexpr bool GlowWanted(bool heroic, std::uint32_t flag, std::uint32_t amnennarSlot)
    {
        return RazorfenDownsRework::LongColdPull(heroic, flag) && amnennarSlot != DungeonKit::State::Done;
    }
}

#endif
