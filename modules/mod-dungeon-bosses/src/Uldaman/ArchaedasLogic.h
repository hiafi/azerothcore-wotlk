/*
 * mod-dungeon-bosses, Uldaman D9: Archaedas (2748), the pure, host-testable part (no engine headers;
 * tests/uldaman_archaedas_test.cpp). His spell ids (UldamanRework.h kSpellsArchaedas, 215070-215119), the text groups,
 * the registry tags (the drill's block 110-119, LESSONS A.3 #4), the tuning (`namespace Tune`, rule 24) and the rules a
 * host test pins: the mode, the marchers per wake (ruling 36, ruling 37), the health marks, the ring and its gaps, a
 * lane's legal ends (s7 #22 A: a vacated statue spot or a doorway gap at least 90 degrees around), the Shatterpoints
 * (s7 #26 (l) A: two marchers meet before either reaches its lane's end; one per marcher), the knockback away from the
 * lane and never off the floor (s7 #26 (k) A), the Guardians' star, the Warders' gaps and Hardening's clock.
 *
 * Build spec: SP 2373-2686 (AR0-AR5, Build spec 2602; the hard mode HM1-HM4 is D9H's, its marcher counts are here:
 * ruling 37), rulings 30, 31, 36, 37; handoff section 3.5 row D9, rules 1-47 and the kick and dispel table, sections
 * 3.6, 3.7, 3.8 (his chamber), 3.9 row 10, 3.10, s7 #10 A, #18 A, #22 A, #26 (i) (k) (l) A, section 10. Health is
 * UldamanRework.h Health: never restated here.
 *
 * No stock code is mirrored: his stock SmartAI 2748 (29 rows) and the earthen rows (7076, 7077, 7309, 10120) are
 * dropped by rev_archaedas_uldaman.sql; the stock spells kept are cast as they are (the awaken looks 10347 and 10254,
 * Destroy Earthen Guards 10604) and Stoned stays the dormant state (rule 41): stock 10255 on the walkers, the shared
 * copy 214721 on him (SPELL_BOSS_STONED below).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_LOGIC_H

#include "DungeonKitMath.h"
#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace UldamanArchaedas
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kSpellsArchaedas;
    using UldamanRework::kWarningFloorMs;

    // The fight's mode (ArchaedasFight.h FightMode): the hard mode is heroic with the package built at the pull.
    enum class Mode : std::uint8_t
    {
        Normal,
        Heroic,
        HardMode,
    };
    inline std::array<char const*, 3> constexpr kModeNames{ { "normal", "heroic", "hardmode" } };

    constexpr std::size_t ModeIndex(Mode m)
    {
        return static_cast<std::size_t>(m);
    }

    // Heroic numbers (H) on heroic and in the hard mode.
    constexpr bool HeroicNumbers(Mode m)
    {
        return m != Mode::Normal;
    }

    // The hard mode needs a heroic map and a built package (RB-24: the verdict follows the package, not the flag).
    constexpr Mode ModeFor(bool heroic, bool packageBuilt)
    {
        return !heroic ? Mode::Normal : packageBuilt ? Mode::HardMode : Mode::Heroic;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (apps/dbc-tools source/npcs/uldaman/archaedas.py; lib/test_uldaman_archaedas.py pins each id and name)
    // ----------------------------------------------------------------------------------------------------------------
    enum ArchaedasSpells : std::uint32_t
    {
        SPELL_WAKE_BEAM             = 215070,   // AR1 a woken statue's 3 s channel to him (SV 1843), a look
        SPELL_MARCHER_HIT           = 215071,   // AR1 a marcher's lane (resolve copy, Physical)
        SPELL_SHATTERPOINT_HIT      = 215072,   // AR1b heroic: the burst at a crossing (resolve copy, Nature)
        SPELL_SHATTERPOINT_LOOK     = 215073,   // AR1b the burst's look on the lane stalker (SV 1463)
        SPELL_WHIRL_LOOK            = 215074,   // AR2 a Guardian's whirl (a DUMMY aura with SV 8182, 17207's look)
        SPELL_WHIRL_HIT             = 215075,   // AR2 the whirl's tick (resolve copy, Physical)
        SPELL_WARDER_HIT            = 215076,   // AR3 a Warder's trample (resolve copy, Physical)
        SPELL_CRACK_HIT             = 215077,   // AR3 the crack's tick (resolve copy, Nature)
        SPELL_CRACK_LOOK            = 215078,   // AR3 the crack's look on a lane stalker (SV 14013, 8 s)
        SPELL_TREMOR_BAR            = 215079,   // AR4 his 2.5 s bar (Nature, InterruptFlags 0; SV 858)
        SPELL_TREMOR_HIT            = 215080,   // AR4 the 12 yd circle (resolve copy, Nature)
        SPELL_HARDENING             = 215081,   // AR5 the Magic slow, stacking (dispel expected; SV 68)
        SPELL_HARDENED              = 215082,   // AR5 petrified 2 s (a stun; SV 2111; not dispellable)
        SPELL_HARDENED_HIT          = 215083,   // AR5 the petrify's hit (script hit, Nature)
        // 215084-215119: spare
    };
    inline std::array<std::uint32_t, 14> constexpr kOwnSpells{ { SPELL_WAKE_BEAM, SPELL_MARCHER_HIT,
        SPELL_SHATTERPOINT_HIT, SPELL_SHATTERPOINT_LOOK, SPELL_WHIRL_LOOK, SPELL_WHIRL_HIT, SPELL_WARDER_HIT,
        SPELL_CRACK_HIT, SPELL_CRACK_LOOK, SPELL_TREMOR_BAR, SPELL_TREMOR_HIT, SPELL_HARDENING, SPELL_HARDENED,
        SPELL_HARDENED_HIT } };
    // Stock spells cast as they are (never edited: rules 16, 40, 41).
    std::uint32_t constexpr SPELL_ARCHAEDAS_AWAKEN_VISUAL = 10347;     // his 1.5 s wake look at the altar's pull
    std::uint32_t constexpr SPELL_STONE_DWARF_AWAKEN_VISUAL = 10254;   // a Guardian's or a Warder's wake look
    // His Stoned (stock row 0's state): the shared copy of 10255 (UldamanRework.h SPELL_STONED_COPY, the Stone Keepers'
    // too), bound to the same stock AuraScript. 10255's EffectMechanic FREEZE is in his stun-immune set 1972, so
    // AddAura refused it and he was never stone before the altar (R-2-S3). The walkers keep 10255 (their addon aura;
    // their immunity sets, -68 and 0, let it through).
    std::uint32_t constexpr SPELL_BOSS_STONED = UldamanRework::SPELL_STONED_COPY;
    static_assert(UldamanRework::kSpellsShared.Contains(SPELL_BOSS_STONED), "the shared slice");
    static_assert(kSpellsArchaedas.Contains(SPELL_WAKE_BEAM) && kSpellsArchaedas.Contains(SPELL_HARDENED_HIT),
        "D9's slice");

    // creature_text 2748 (rule 33: 0-based as SP prints them; 0-3 are stock and stay; 7-10 are the hard mode's, D9H).
    enum ArchaedasTexts : std::uint8_t
    {
        SAY_AGGRO                   = 0,    // stock: the pull
        YELL_GUARDIANS              = 1,    // stock: 70%, AR2
        YELL_WARDERS                = 2,    // stock: 40%, AR3
        SAY_KILL                    = 3,    // stock: a player killed
        EMOTE_WAKE                  = 4,    // AR1 each wake
        EMOTE_TREMOR                = 5,    // AR4
        YELL_HARD_MODE              = 6,    // the armed pull (in place of line 0)
        // 7-10: the hard mode's (D9H: HM1 reshuffle, HM3 Holy / Arcane hammer, HM4 the Wall of Stone)
        YELL_DEATH                  = 11,
    };
    std::uint8_t constexpr kFirstHardModeText = 7;
    std::uint8_t constexpr kLastHardModeText = 10;

    // ----------------------------------------------------------------------------------------------------------------
    // Registry tags: Archaedas's block 110-119 (STAGE-G1 "Tag blocks"; the drill's row 10 is G2's, diffed at WP close,
    // LESSONS A.3 #4). The hard mode's block is 120-139 (D9H).
    // ----------------------------------------------------------------------------------------------------------------
    enum ArchaedasTags : std::uint32_t
    {
        TAG_LANE                    = 110,  // Zone/110: a marcher's lane (AR1)
        TAG_SHATTERPOINT            = 111,  // Zone/111: a Shatterpoint (AR1b, heroic)
        TAG_WHIRL                   = 112,  // Zone/112: a Guardian's whirl (AR2)
        TAG_WARDER                  = 113,  // Zone/113: a Warder's trample (AR3)
        TAG_CRACK                   = 114,  // Zone/114: a Warder's crack (AR3, lasting)
        TAG_TREMOR                  = 115,  // Zone/115: Tremor (AR4)
    };
    inline std::array<std::uint32_t, 6> constexpr kDrillTags{ { TAG_LANE, TAG_SHATTERPOINT, TAG_WHIRL, TAG_WARDER,
        TAG_CRACK, TAG_TREMOR } };
    std::uint32_t constexpr kTagBlockFirst = 110;
    std::uint32_t constexpr kTagBlockLast = 119;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constant, timers named, the 1.5 s warning floor asserted; percents are of the
    // reference row: N = level 40 normal, H = level 60 heroic and the hard mode; s3.6)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // The pull (stock SmartAI rows 1-4): the altar's SetData(1, 1), his awaken look, 4 s later he loses Stoned and
        // attacks the closest player within 80 yd. Under the instance's stale-altar guard (kArchaedasIdleResetMs).
        std::uint32_t constexpr kWakeDelayMs = 4000;
        float constexpr kWakeTargetYd = 80.f;
        static_assert(kWakeDelayMs < UldamanRework::kArchaedasIdleResetMs, "the wake beats the stale-altar guard");

        // AR1 Wake the Hall
        std::uint32_t constexpr kWakeFirstMs = 8000;
        NH<std::uint32_t> constexpr kWakeEveryMs{ 12000, 9000 };   // the hard mode keeps heroic's 9 s
        std::uint32_t constexpr kLaneWarnMs = 3000;                 // the lane drawn 3 s before the statue steps down
        static_assert(kLaneWarnMs >= kWarningFloorMs, "SYS 4");
        float constexpr kMarcherSpeed = 4.f;                        // yd/s (s7 #25 A: built as written)
        float constexpr kLaneWidthYd = 3.f;                         // SP "its 3 yd path" (FF: Line(statue, gap, 3))
        NH<float> constexpr kMarcherPct{ 40.f, 60.f };              // and a knockback; no Weakened (SP Penalty None)
        float constexpr kMinLaneSeparationDeg = 90.f;               // s7 #22 A, ruling 31
        // Marchers per wake (rulings 31, 36, 37): normal 2, then 3 after 70%; heroic 3, plus one at every 20% of his
        // health, no cap (the ceiling below is a net, rule 44, never a design cap). The hard mode wakes twice heroic's
        // count (user decision 2 A, 2026-11-27): its marchers alternate Holy and Arcane and a player's own color is
        // safe, so each color's half (the lanes dangerous to the other color's players) is heroic's count: 6, 8, 10,
        // 12, 14 (ArchaedasHardModeLogic.h DangerousLanesPerPlayer pins it).
        std::uint32_t constexpr kNormalMarchers = 2;
        std::uint32_t constexpr kNormalMarchersAfter70 = 3;
        std::uint32_t constexpr kHeroicMarchers = 3;
        std::uint32_t constexpr kHardModeColors = 2;                // the hard mode: heroic's count per color
        std::uint32_t constexpr kMarcherCeiling = 40;               // lit or walking at once (44 statues); logged once
        // A marcher reaches its end within this; this long after its walk should have ended it is set down there.
        float constexpr kArriveYd = 1.f;
        std::uint32_t constexpr kArriveGraceMs = 3000;

        // AR1 the knockback (s7 #26 (k) A): away from the lane, never off the chamber floor.
        float constexpr kKnockYd = 8.f;
        float constexpr kKnockSpeedZ = 7.f;
        float constexpr kKnockMinYd = 2.f;          // a throw the floor cuts shorter than this goes to the other side
        float constexpr kFloorSafeRadiusYd = 29.f;  // inside the statue ring (r 30.6 to 32.2; floor to r 30 is 100%)

        // AR1b Shatterpoints (heroic and the hard mode; s7 #26 (l) A)
        float constexpr kShatterRadiusYd = 10.f;
        float constexpr kShatterPct = 70.f;                         // H only
        std::uint32_t constexpr kShatterLookMs = 3000;              // the burst stalker's life
        // A shattered statue re-forms (user decision 1 A, 2026-11-27): this long after the burst it is stone again on
        // its post (its spawn spot), or the free ring spot nearest it when another statue stands there, and wakes
        // again like any other. Without it every burst took two of the 44 for the rest of the pull and the late wakes
        // of heroic and the hard mode found almost none (R-2-S3 M-1). 6 s: two thirds of a wake, so a pair that bursts
        // is back before the wake after next; the ring planner's host test (uldaman_archaedas_test TestRingHolds) holds
        // every wake's count over a 180 s pull at 6 s and fails at 30 s.
        std::uint32_t constexpr kShatterReformMs = 6000;
        std::uint32_t constexpr kShatterReformRetryMs = 1000;       // no free spot (never on the real ring): again

        // AR2 the Guardians' patrol (at 70%)
        float constexpr kGuardiansPct = 70.f;
        std::uint32_t constexpr kGuardianWakeMs = 2000;             // the yell to the first step (the whirl's warning)
        static_assert(kGuardianWakeMs >= kWarningFloorMs, "SYS 4");
        float constexpr kGuardianSpeed = 2.5f;                      // yd/s (stock walk 1.0 x 2.5; SP gives none)
        NH<float> constexpr kWhirlRadiusYd{ 5.f, 6.f };
        NH<float> constexpr kWhirlPctPerSec{ 15.f, 25.f };
        std::uint32_t constexpr kWhirlTickMs = 1000;
        std::uint32_t constexpr kWhirlLifeMs = 20 * 60 * 1000;      // "the rest of the fight" (canceled at its end)
        std::size_t constexpr kGuardianCount = 6;
        std::size_t constexpr kStarStep = 2;                        // each Guardian walks to the one two places on

        // AR3 the Vault Warders (at 40%)
        float constexpr kWardersPct = 40.f;
        std::uint32_t constexpr kWarderWakeMs = 2000;               // the yell to the first leg's band
        static_assert(kWarderWakeMs >= kWarningFloorMs, "SYS 4");
        float constexpr kWarderSpeed = 2.f;                         // yd/s
        float constexpr kWarderRadiusYd = 6.f;                      // a 6 yd circle: a 12 yd band along the leg
        NH<float> constexpr kWarderPct{ 50.f, 75.f };               // and a knockback
        std::uint32_t constexpr kWarderNextLegLeadMs = 2000;        // the next leg drawn this long before the arrival
        static_assert(kWarderNextLegLeadMs >= kWarningFloorMs, "SYS 4");
        float constexpr kWarderGapRadiusYd = 28.f;                  // a leg's end in a gap, inside the ring
        std::uint32_t constexpr kCrackEveryMs = 1000;               // a crack every 2 yd behind each Warder
        std::uint32_t constexpr kCrackMs = 8000;
        std::uint32_t constexpr kCrackTickMs = 1000;
        float constexpr kCrackRadiusYd = 3.f;
        NH<float> constexpr kCrackPctPerSec{ 8.f, 12.f };
        std::uint32_t constexpr kCrackLookEvery = 2;                // one crack look stalker every second crack

        // AR4 Tremor
        std::uint32_t constexpr kTremorFirstMs = 12000;
        std::uint32_t constexpr kTremorEveryMs = 15000;
        std::uint32_t constexpr kTremorCastMs = 2500;
        static_assert(kTremorCastMs >= kWarningFloorMs, "SYS 4");
        std::uint32_t constexpr kTremorRetryMs = 1000;              // rule 15: a refused bar retries in 1 s
        float constexpr kTremorRadiusYd = 12.f;
        NH<float> constexpr kTremorPct{ 40.f, 60.f };

        // AR5 Hardening
        std::uint32_t constexpr kHardeningFirstMs = 6000;
        std::uint32_t constexpr kHardeningEveryMs = 15000;
        std::uint32_t constexpr kHardeningMs = 10000;               // then petrified
        // The aura outlives the script's 10 s clock by this much (R-2-S3 M-2): players update before creatures in a
        // map tick, so an aura set to exactly the time left expired in the carrier's own update before the boss saw
        // 10 s, read as a dispel, and the petrify never fired. The script ends it at 10 s either way.
        std::uint32_t constexpr kHardeningAuraSlackMs = 1000;
        std::uint32_t constexpr kHardeningStackEveryMs = 2000;
        std::uint32_t constexpr kHardeningMaxStacks = 5;            // 1 at the apply, one more every 2 s: 5 by 8 s
        std::int32_t constexpr kHardeningSlowPctPerStack = 15;
        std::uint32_t constexpr kHardenedMs = 2000;                 // the shared loss-of-control rule (2 s)
        NH<float> constexpr kHardenedPct{ 20.f, 30.f };
        std::uint8_t constexpr kHardeningDispelPriority = 2;
        std::uint32_t constexpr kHardeningRetryMs = 1000;           // nobody to harden: try again

        // HM2 (the package's own-color stop): D9 asks the package about players this close to a walking marcher.
        float constexpr kTouchYd = 2.5f;
        std::uint32_t constexpr kTouchPollMs = 250;

        // The kill line's cooldown (stock SmartAI row 6: 5 s).
        std::uint32_t constexpr kKillLineCooldownMs = 5000;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Marchers per wake and the health marks
    // ----------------------------------------------------------------------------------------------------------------

    // `steps`: the 20% marks crossed (80, 60, 40, 20: heroic and the hard mode); `guardiansAwake`: 70% crossed.
    constexpr std::uint32_t MarchersPerWake(Mode mode, std::uint32_t steps, bool guardiansAwake)
    {
        switch (mode)
        {
            case Mode::Normal:
                return guardiansAwake ? Tune::kNormalMarchersAfter70 : Tune::kNormalMarchers;
            case Mode::Heroic:
                return Tune::kHeroicMarchers + steps;
            case Mode::HardMode:
                return Tune::kHardModeColors * (Tune::kHeroicMarchers + steps);
        }
        return 0;
    }

    enum class Mark : std::uint8_t
    {
        Step,           // one more marcher per wake (heroic, the hard mode)
        Guardians,      // AR2 (70%)
        Warders,        // AR3 (40%)
    };

    struct HealthMark
    {
        float pct = 0.f;
        Mark what = Mark::Step;
    };

    // Highest first; at one percent the phase change comes before the step (40%: the Warders, then the step).
    inline std::vector<HealthMark> MarksFor(Mode mode)
    {
        std::vector<HealthMark> out{ { Tune::kGuardiansPct, Mark::Guardians }, { Tune::kWardersPct, Mark::Warders } };
        if (HeroicNumbers(mode))
            for (float const pct : { 80.f, 60.f, 40.f, 20.f })
                out.push_back({ pct, Mark::Step });
        std::stable_sort(out.begin(), out.end(), [](HealthMark const& a, HealthMark const& b)
        {
            return a.pct > b.pct;
        });
        return out;
    }

    // The marks of `left` crossed at `healthPct` (highest first), removed from `left`: each fires once per pull.
    inline std::vector<HealthMark> TakeCrossed(std::vector<HealthMark>& left, float healthPct)
    {
        std::vector<HealthMark> out;
        while (!left.empty() && healthPct <= left.front().pct)
        {
            out.push_back(left.front());
            left.erase(left.begin());
        }
        return out;
    }

    // The package's thresholds (ArchaedasFight.h HealthThresholds): each once per pull, highest first.
    class ThresholdLatch
    {
    public:
        void Arm(std::vector<float> thresholds)
        {
            _left = std::move(thresholds);
            std::sort(_left.begin(), _left.end(), [](float a, float b) { return a > b; });
        }

        std::vector<float> Crossed(float healthPct)
        {
            std::vector<float> out;
            while (!_left.empty() && healthPct <= _left.front())
            {
                out.push_back(_left.front());
                _left.erase(_left.begin());
            }
            return out;
        }

        std::size_t Left() const { return _left.size(); }
        void Clear() { _left.clear(); }

    private:
        std::vector<float> _left;
    };

    // RB-17: a beat never starves another (the next due is at least half a period from now).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The chamber (handoff 3.8, NAVMESH 9): a flat disc of r 32 around his spawn; 44 statues in four arcs of 11; four
    // gaps of 44-46 degrees at bearings 26 (the Vault), 114.5 (an alcove), 204.5 (the lower door), 295.5 (an alcove).
    // Bearings are the map's orientation (0 = +x, north; increasing toward +y, west), as NAVMESH prints them.
    // ----------------------------------------------------------------------------------------------------------------
    inline Vec2 Center()
    {
        return UldamanRework::kArchaedasSpawn.XY();
    }

    float constexpr kRingRadiusYd = 31.3f;                          // the statues' median radius
    inline std::array<float, 4> constexpr kGapBearingsDeg{ { 26.f, 114.5f, 204.5f, 295.5f } };
    float constexpr kGapSlotOffsetDeg = 9.f;                        // two lane ends a gap, 4.9 yd off its middle
    std::size_t constexpr kGapSlotsPerGap = 2;
    std::size_t constexpr kGapSlots = kGapBearingsDeg.size() * kGapSlotsPerGap;

    constexpr float DegToRad(float deg)
    {
        return deg * DungeonKit::kPi / 180.f;
    }

    // The bearing of `p` from `center` (the chamber's middle), degrees [0, 360).
    inline float BearingDeg(Vec2 p, Vec2 center = Center())
    {
        return DungeonKit::BearingTo(center, p) * 180.f / DungeonKit::kPi;
    }

    // The smaller angle between two bearings, degrees [0, 180].
    inline float AngleBetweenDeg(float a, float b)
    {
        float const d = std::fmod(std::fabs(a - b), 360.f);
        return d > 180.f ? 360.f - d : d;
    }

    inline Vec2 OnRing(float bearingDeg, float radius, Vec2 center = Center())
    {
        return DungeonKit::Advance(center, DegToRad(bearingDeg), radius);
    }

    // The gaps' lane ends (s7 #22 A "a doorway gap"): two a gap, either side of its middle (the middle of each alcove
    // gap is a Warder's post).
    inline std::array<Vec2, kGapSlots> GapSlots()
    {
        std::array<Vec2, kGapSlots> out{};
        for (std::size_t g = 0; g < kGapBearingsDeg.size(); ++g)
        {
            out[g * kGapSlotsPerGap] = OnRing(kGapBearingsDeg[g] - kGapSlotOffsetDeg, kRingRadiusYd);
            out[g * kGapSlotsPerGap + 1] = OnRing(kGapBearingsDeg[g] + kGapSlotOffsetDeg, kRingRadiusYd);
        }
        return out;
    }

    // A Warder's leg end in gap `g` (AR3: "from door to a random gap and on to the next").
    inline Vec2 WarderGapPoint(std::size_t g)
    {
        return OnRing(kGapBearingsDeg[g % kGapBearingsDeg.size()], Tune::kWarderGapRadiusYd);
    }

    // The gap nearest `p` by bearing.
    inline std::size_t NearestGap(Vec2 p)
    {
        float const b = BearingDeg(p);
        std::size_t best = 0;
        for (std::size_t g = 1; g < kGapBearingsDeg.size(); ++g)
            if (AngleBetweenDeg(b, kGapBearingsDeg[g]) < AngleBetweenDeg(b, kGapBearingsDeg[best]))
                best = g;
        return best;
    }

    // A Warder's next gap: one of the other three (`roll(n)` gives [0, n)); never the one it stands in.
    inline std::size_t NextWarderGap(std::size_t current, std::function<std::uint32_t(std::uint32_t)> const& roll)
    {
        std::size_t const n = kGapBearingsDeg.size();
        std::uint32_t const k = roll ? roll(std::uint32_t(n - 1)) % std::uint32_t(n - 1) : 0;
        return (current % n + 1 + k) % n;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lanes (AR1)
    // ----------------------------------------------------------------------------------------------------------------

    // A ring spot: a statue's spawn spot, or a gap slot.
    struct RingSpot
    {
        Vec2 at;
        bool gap = false;
    };

    // The legal ends of a lane from `start`: the free spots at least kMinLaneSeparationDeg around the ring from it
    // (s7 #22 A). A start near the middle (a statue stopped mid-floor in the hard mode) has no bearing: any free spot.
    inline std::vector<std::size_t> LaneEnds(Vec2 start, std::span<RingSpot const> spots, std::vector<bool> const& free,
        float minSeparationDeg = Tune::kMinLaneSeparationDeg)
    {
        std::vector<std::size_t> out;
        bool const centered = DungeonKit::Distance(start, Center()) < 3.f;
        float const from = BearingDeg(start);
        for (std::size_t i = 0; i < spots.size() && i < free.size(); ++i)
            if (free[i] && (centered || AngleBetweenDeg(from, BearingDeg(spots[i].at)) >= minSeparationDeg))
                out.push_back(i);
        return out;
    }

    // Decision 1 A: where a shattered statue re-forms. Its post (`post`, its own spawn spot) when that is free;
    // otherwise the free spot nearest the post by bearing (a vacated statue spot or a gap slot; ties to the lower
    // index). nullopt: no spot free (cannot happen on the real ring: 8 gap slots plus every statue off it).
    inline std::optional<std::size_t> ReformSpot(std::size_t post, std::span<RingSpot const> spots,
        std::vector<bool> const& free)
    {
        if (post < spots.size() && post < free.size() && free[post])
            return post;
        float const home = post < spots.size() ? BearingDeg(spots[post].at) : 0.f;
        std::optional<std::size_t> best;
        float bestDeg = 0.f;
        for (std::size_t i = 0; i < spots.size() && i < free.size(); ++i)
        {
            if (!free[i])
                continue;
            float const d = AngleBetweenDeg(home, BearingDeg(spots[i].at));
            if (!best || d < bestDeg)
            {
                best = i;
                bestDeg = d;
            }
        }
        return best;
    }

    constexpr std::uint32_t WalkMs(float distanceYd, float speedYdPerSec)
    {
        return speedYdPerSec <= 0.f ? 0 : static_cast<std::uint32_t>(distanceYd / speedYdPerSec * 1000.f + 0.5f);
    }

    // Two segments' crossing (nullopt: parallel, or they do not cross between their ends).
    inline std::optional<Vec2> SegmentCross(Vec2 a0, Vec2 a1, Vec2 b0, Vec2 b1)
    {
        float const rx = a1.x - a0.x;
        float const ry = a1.y - a0.y;
        float const sx = b1.x - b0.x;
        float const sy = b1.y - b0.y;
        float const den = rx * sy - ry * sx;
        if (std::fabs(den) < 1e-6f)
            return std::nullopt;
        float const qx = b0.x - a0.x;
        float const qy = b0.y - a0.y;
        float const t = (qx * sy - qy * sx) / den;
        float const u = (qx * ry - qy * rx) / den;
        if (t < 0.f || t > 1.f || u < 0.f || u > 1.f)
            return std::nullopt;
        return Vec2{ a0.x + t * rx, a0.y + t * ry };
    }

    // A walking (or lit) marcher's lane as the Shatterpoint planner sees it.
    struct LaneRun
    {
        std::uint32_t id = 0;
        Vec2 from;
        Vec2 to;
        std::uint64_t walkAtMs = 0;     // it steps down (the lane's warning ends)
        float speed = Tune::kMarcherSpeed;
        bool planned = false;           // it already has its one Shatterpoint
        bool fresh = false;             // woken in this wake
    };

    inline std::uint64_t ArriveMs(LaneRun const& l, Vec2 p)
    {
        return l.walkAtMs + WalkMs(DungeonKit::Distance(l.from, p), l.speed);
    }

    inline std::uint64_t EndMs(LaneRun const& l)
    {
        return l.walkAtMs + WalkMs(DungeonKit::Distance(l.from, l.to), l.speed);
    }

    struct ShatterPlan
    {
        std::uint32_t a = 0;
        std::uint32_t b = 0;
        Vec2 at;
        std::uint64_t meetMs = 0;
    };

    // s7 #26 (l) A: the two meet at the crossing when the second gets there; a Shatterpoint only when that is before
    // either reaches its lane's end.
    inline std::optional<ShatterPlan> MeetOf(LaneRun const& a, LaneRun const& b)
    {
        std::optional<Vec2> const at = SegmentCross(a.from, a.to, b.from, b.to);
        if (!at)
            return std::nullopt;
        std::uint64_t const meet = std::max(ArriveMs(a, *at), ArriveMs(b, *at));
        if (meet >= EndMs(a) || meet >= EndMs(b))
            return std::nullopt;
        return ShatterPlan{ a.id, b.id, *at, meet };
    }

    // The Shatterpoints a wake adds: pairs with at least one fresh lane, both without a plan, earliest meeting first,
    // each marcher in one at most (both are gone at the burst). `allowed` filters a pair (the hard mode: two colors).
    inline std::vector<ShatterPlan> PlanShatters(std::vector<LaneRun> const& lanes,
        std::function<bool(std::uint32_t, std::uint32_t)> const& allowed = {})
    {
        std::vector<ShatterPlan> candidates;
        for (std::size_t i = 0; i < lanes.size(); ++i)
            for (std::size_t j = i + 1; j < lanes.size(); ++j)
            {
                LaneRun const& a = lanes[i];
                LaneRun const& b = lanes[j];
                if ((!a.fresh && !b.fresh) || a.planned || b.planned)
                    continue;
                if (std::optional<ShatterPlan> const p = MeetOf(a, b))
                    if (!allowed || allowed(a.id, b.id))
                        candidates.push_back(*p);
            }
        std::stable_sort(candidates.begin(), candidates.end(), [](ShatterPlan const& x, ShatterPlan const& y)
        {
            return x.meetMs < y.meetMs;
        });
        std::vector<ShatterPlan> out;
        std::vector<std::uint32_t> used;
        for (ShatterPlan const& p : candidates)
        {
            if (std::find(used.begin(), used.end(), p.a) != used.end()
                || std::find(used.begin(), used.end(), p.b) != used.end())
                continue;
            used.push_back(p.a);
            used.push_back(p.b);
            out.push_back(p);
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The knockback (s7 #26 (k) A)
    // ----------------------------------------------------------------------------------------------------------------

    struct Knock
    {
        float bearing = 0.f;            // radians, the throw's direction
        float distance = 0.f;           // yd (0: a hop where they stand)
    };

    // The yards from `p` along `bearing` before leaving the disc of `radius` around `center` (0 when outside).
    inline float RoomAlong(Vec2 center, float radius, Vec2 p, float bearing)
    {
        float const dx = std::cos(bearing);
        float const dy = std::sin(bearing);
        float const px = p.x - center.x;
        float const py = p.y - center.y;
        float const b = px * dx + py * dy;
        float const c = px * px + py * py - radius * radius;
        if (c > 0.f)
            return 0.f;     // already outside the safe disc: no throw adds to it
        float const disc = b * b - c;
        return std::max(0.f, -b + std::sqrt(std::max(0.f, disc)));
    }

    // Away from the lane's line (perpendicular, on the player's side), `wantYd` long, cut to the floor's safe disc; a
    // throw cut under kKnockMinYd goes to the other side instead (across the lane, never off the floor), and with no
    // room either way it is a hop. A player on the line goes to the middle's side.
    inline Knock KnockFromLane(Vec2 laneFrom, Vec2 laneTo, Vec2 p, float wantYd = Tune::kKnockYd,
        Vec2 center = Center(), float floorRadius = Tune::kFloorSafeRadiusYd)
    {
        float const lx = laneTo.x - laneFrom.x;
        float const ly = laneTo.y - laneFrom.y;
        float const len = std::hypot(lx, ly);
        float const ux = len > 1e-4f ? lx / len : 1.f;
        float const uy = len > 1e-4f ? ly / len : 0.f;
        float const nx = -uy;           // the lane's left normal
        float const ny = ux;
        float side = (p.x - laneFrom.x) * nx + (p.y - laneFrom.y) * ny;
        if (std::fabs(side) < 0.05f)
            side = (center.x - p.x) * nx + (center.y - p.y) * ny;
        float const sign = side >= 0.f ? 1.f : -1.f;
        float out = std::atan2(ny * sign, nx * sign);
        if (out < 0.f)
            out += DungeonKit::kTwoPi;
        float const need = std::min(wantYd, Tune::kKnockMinYd);
        float const room = RoomAlong(center, floorRadius, p, out);
        if (room >= need)
            return Knock{ out, std::min(wantYd, room) };
        float back = out + DungeonKit::kPi;
        if (back >= DungeonKit::kTwoPi)
            back -= DungeonKit::kTwoPi;
        float const roomBack = RoomAlong(center, floorRadius, p, back);
        if (roomBack >= need)
            return Knock{ back, std::min(wantYd, roomBack) };
        return Knock{ out, 0.f };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Guardians' star (AR2) and Hardening's clock (AR5)
    // ----------------------------------------------------------------------------------------------------------------

    // The order of `points` by bearing from the middle (an index list); the star pairs a Guardian with the one
    // kStarStep places on: six chords 30.1 to 31.4 yd, 8.0 to 9.9 yd from him (NAVMESH 9).
    inline std::vector<std::size_t> ByBearing(std::span<Vec2 const> points)
    {
        std::vector<std::size_t> order(points.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
        {
            return BearingDeg(points[a]) < BearingDeg(points[b]);
        });
        return order;
    }

    constexpr std::size_t StarPartner(std::size_t rank, std::size_t count)
    {
        return count ? (rank + Tune::kStarStep) % count : 0;
    }

    // Stacks a Hardening carrier should wear `elapsedMs` after the apply (1, then one more every 2 s, capped).
    constexpr std::uint32_t HardeningStacksAt(std::uint32_t elapsedMs)
    {
        std::uint32_t const n = 1 + elapsedMs / Tune::kHardeningStackEveryMs;
        return n < Tune::kHardeningMaxStacks ? n : Tune::kHardeningMaxStacks;
    }

    constexpr bool HardeningPetrifies(std::uint32_t elapsedMs)
    {
        return elapsedMs >= Tune::kHardeningMs;
    }

    // The aura's duration set at the apply and at each stack `elapsedMs` in: the script's time left plus the slack, so
    // the aura is still on the carrier in the tick the script petrifies (a stack never resets the 10 s clock).
    constexpr std::int32_t HardeningAuraLeftMs(std::uint32_t elapsedMs)
    {
        std::uint32_t const left = elapsedMs < Tune::kHardeningMs ? Tune::kHardeningMs - elapsedMs : 0;
        return static_cast<std::int32_t>(left + Tune::kHardeningAuraSlackMs);
    }
}

#endif
