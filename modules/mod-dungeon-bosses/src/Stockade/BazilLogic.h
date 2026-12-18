/*
 * mod-dungeon-bosses, Stormwind Stockade D6: Bazil Thredd (1716), pure half (no engine headers;
 * tests/stockade_bazil_test.cpp). Build spec docs/dungeons/stormwind-stockade-rework.md "Bazil Thredd" (BT1-BT7, SP
 * 1390-1778), handoff section 3.5 D6 digest, 3.6 (numbers), 3.8 (rooms), section 7 (#11, #12, #20, #24 A, #28 A, #30)
 * and section 10 (#20: he runs out through his door at the pull and fights in Hamhock's hall on every difficulty).
 *
 * What lives here: his spell ids (inside StockadeRework::kSpellsBazil; apps/dbc-tools
 * source/npcs/stormwind_stockade/bazil_thredd.py declares the same ids), his text groups, the drill tags his shapes
 * carry, every percent and timer (`namespace Tune`, rule 24), the wave sizes (BT1, by the rescued count), Riled's cap,
 * the marks' growth (BT4), the cloud set's geometry (BT2 at his feet, BT3 the nearest cloud, BT6 heroic: every cloud
 * the cone touches is blown away), the "behind" spot of a strike (rule 44), the beat clock (RB-17) and the health
 * thresholds (the Last Rally at 50%, the normal Flurry and dashes below 50%, the hard mode package's own).
 *
 * The hall (s10 #20, NAVMESH 5, re-measured by D6 on the B0 mesh cache, which matches the live container's 034
 * mmtiles): round, 767 sq yd, floor radius 14.5 to 16.6 about (105.1, -106.1), largest disc r 14.5, no pillars; his
 * walk out is 34.3 yd (4.3 s at a run) from his chamber spawn to the hall's center through his door (97.5, -121.2);
 * the rioters' entry (98.91, -118.55) is 13.9 yd from the center (14.2 yd by path, 1.8 s at a run).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_BAZIL_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_BAZIL_LOGIC_H

#include "DungeonKitMath.h"
#include "StockadeRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace StockadeBazil
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using StockadeRework::kSpellsBazil;

    // The fight's mode (BazilFight.h FightMode): the hard mode is heroic with D6H's package built.
    enum class Mode : std::uint8_t
    {
        Normal,
        Heroic,
        HardMode,
    };

    // Heroic numbers apply to the hard mode too (SP: "HM = hard mode, at heroic values unless a row says otherwise").
    constexpr bool HeroicValues(Mode mode)
    {
        return mode != Mode::Normal;
    }

    constexpr char const* ModeName(Mode mode)
    {
        switch (mode)
        {
            case Mode::Heroic:
                return "heroic";
            case Mode::HardMode:
                return "hardmode";
            default:
                return "normal";
        }
    }

    constexpr Mode ModeFor(bool heroic, bool hardMode)
    {
        return !heroic ? Mode::Normal : (hardMode ? Mode::HardMode : Mode::Heroic);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (216870-216888; bazil_thredd.py). 216889-216929 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum BazilSpells : std::uint32_t
    {
        SPELL_RALLY             = kSpellsBazil.first + 0,   // BT1 the 1.5 s shout bar (not kickable), SV 246
        SPELL_RILED             = kSpellsBazil.first + 1,   // BT1 +25% damage done a stack on a rioter
        SPELL_SMOKE_BOMB        = kSpellsBazil.first + 2,   // BT2 the 1.5 s palm bar (not kickable), SV 1164's kit
        SPELL_SMOKE_BURST       = kSpellsBazil.first + 3,   // BT2 the burst to everyone: 8% / 15% Nature (refflat)
        SPELL_SMOKE_CLOUD       = kSpellsBazil.first + 4,   // BT2 the cloud stalker's look (SV 90950)
        SPELL_CHOKING_TICK      = kSpellsBazil.first + 5,   // BT2 the cloud's tick, 10% / 20% Nature (resolve copy)
        SPELL_CHOKING           = kSpellsBazil.first + 6,   // BT2 a player in smoke: -50% hit, melee and spells
        SPELL_SHROUDED          = kSpellsBazil.first + 7,   // BT2 he stands in smoke: -75% damage taken
        SPELL_INTO_THE_SMOKE    = kSpellsBazil.first + 8,   // BT4 / BT5 the vanish look (SV 255) on him or a rioter
        SPELL_MARKED            = kSpellsBazil.first + 9,   // BT4 / BT5 the mark's clock on a player (SV 3239)
        SPELL_OUT_OF_THE_SMOKE  = kSpellsBazil.first + 10,  // BT4 the strike, 40% / 60% Physical + Weakened (resolve)
        SPELL_FLURRY            = kSpellsBazil.first + 11,  // BT6 the 1.5 s wind-up bar (not kickable)
        SPELL_FLURRY_BLADES     = kSpellsBazil.first + 12,  // BT6 the 3 s blades look on him (SV 90955)
        SPELL_FLURRY_TICK       = kSpellsBazil.first + 13,  // BT6 the cone's tick, 10% / 15% Physical (resolve copy)
        SPELL_FLURRY_TANK       = kSpellsBazil.first + 14,  // BT6 the same tick on his victim (refflat, rule 17)
        SPELL_DASH              = kSpellsBazil.first + 15,  // BT3 the dash look (SV 867)
        SPELL_CLOUD_CLEARED     = kSpellsBazil.first + 16,  // BT6 heroic / HM4: a cloud blown away (SV 12200)
        SPELL_AMBUSH            = kSpellsBazil.first + 17,  // BT5 heroic: a rioter's strike, 60% Physical (resolve)
        SPELL_GUARDED_STRIKE    = kSpellsBazil.first + 18,  // HM9: a player soaking a guard's mark, 60% (refflat)
    };
    std::uint32_t constexpr kSpellsUsed = 19;
    static_assert(kSpellsBazil.Contains(kSpellsBazil.first + kSpellsUsed - 1), "D6's spells stay in its slice");

    // Stock kept (SmartAI 1716 row 0 is dropped by the S0 rev and cast here instead).
    std::uint32_t constexpr SPELL_DUAL_WIELD = 674;     // passive, cast out of combat (stock row 0)

    // The invisible stalker skin (V's DISPLAY_INVISIBLE_STALKER, _visuals.py): a rioter in the smoke wears it (BT5).
    std::uint32_t constexpr kInvisibleDisplay = 11686;

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 1716 group 0 the nine stock aggro lines; 9-13 new, D6's; 14-17 the hard mode's, D6H's)
    // ----------------------------------------------------------------------------------------------------------------
    enum BazilTexts : std::uint8_t
    {
        SAY_AGGRO           = 0,    // stock, nine lines ("Tell the Warden this prison is ours now!")
        YELL_RALLY          = 9,    // "To me, brothers! Death to the Warden's men!" (BT1)
        EMOTE_SMOKE_BOMB    = 10,   // "%s palms a smoke bomb!" (BT2)
        EMOTE_MARK          = 11,   // "%s vanishes into the smoke. $n is marked!" (BT4)
        EMOTE_FLURRY        = 12,   // "%s raises both blades!" (BT6)
        YELL_LAST_RALLY     = 13,   // "Every cell! Every man! Now!" (the Last Rally)
    };
    std::uint8_t constexpr kFirstHardModeText = 14;     // 14-17: D6H's (BazilFight::Say)

    // The Rescued Stockade Guard 301527 (a shared entry): D6's band is 50-59 (D6H's 60-69).
    std::uint8_t constexpr GUARD_YELL_HOLD_DOOR = 50;   // "Hold the door!" (PT1: the door duel, once per Rally)

    // The drill tags of G1's `stockade-shapes` row 7 (mod-boss-mechanics src/MechanicDrill.h kStkTag*, G1's numbers):
    // the registry shapes carry them so a sweep reads the boss's shapes as the drill's. 476 and 477 are D6's own tags
    // inside the Stockade block (450-479), with no drill row (no bar).
    std::uint32_t constexpr kTagSmoke = 470;        // kStkTagSmoke: a choke tick in a cloud
    std::uint32_t constexpr kTagShrouded = 471;     // kStkTagShrouded (the drill's boss-in-cloud; unused live)
    std::uint32_t constexpr kTagMark = 472;         // kStkTagMark: Out of the Smoke's 4 yd circles
    std::uint32_t constexpr kTagFlurry = 473;       // kStkTagFlurry: the 8 yd 90 degree Flurry
    std::uint32_t constexpr kTagAmbush = 476;       // BT5 heroic: a rioter's strike circle
    std::uint32_t constexpr kTagGuardMark = 477;    // HM9: a guard's mark, a 1-body Soak

    // Kill order (boss data): Stockade Rioter above Bazil (SP BT1, the Bots section). Higher kills first.
    std::int8_t constexpr kKillRioter = 2;
    std::int8_t constexpr kKillBazil = 1;
    static_assert(kKillRioter > kKillBazil, "SP: Stockade Rioter above Bazil");

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // The pull (s10 #20): he runs out of his chamber through his door to the hall's center and fights there.
        std::uint32_t constexpr kRunOutMaxMs = 6000;        // 4.3 s measured; past this he is placed (logged)
        float constexpr kRunOutArriveYd = 2.f;              // close enough to the spot to start fighting

        // BT1 Rally (the stock Battle Shout changed)
        std::uint32_t constexpr kRallyCastMs = 1500;
        std::uint32_t constexpr kRallyFirstMs = 10000;
        std::uint32_t constexpr kRallyEveryMs = 25000;
        float constexpr kLastRallyPct = 50.f;               // one extra Rally at once
        std::uint32_t constexpr kWaveBase = 6;
        std::uint32_t constexpr kWaveGrowthHeroic = 1;      // per earlier Rally, no cap (heroic)
        float constexpr kRiledPctPerStack = 25.f;           // damage dealt (the DBC per-stack amount)
        inline constexpr NH<std::uint32_t> kRiledCap{ 3, 0 };   // 0: no design cap (heroic)
        // Rule 48: technical ceilings of the uncapped heroic counts, logged when reached (never a design cap).
        std::uint32_t constexpr kRiledCeiling = 100;        // the DBC stack limit (2,500% damage)
        std::uint32_t constexpr kWaveCeiling = 30;          // rioters a single wave can bring
        std::uint32_t constexpr kLiveRioterCeiling = 60;    // rioters alive at once
        std::uint32_t constexpr kReassertMs = 1000;         // rule 25: Riled's stacks every second
        // The door roster's cosmetic stop (SP BT1: one rioter per three guards is stopped at the door). PT1 (user
        // 2026-12-18, ruling A): the stopped rioter runs to his guard (at most kStopRunMaxMs, then the duel starts
        // where he is, logged), they duel kStopDuelMs, trading swings (each side one EMOTE_ONESHOT_ATTACK1H every
        // kStopSwingMs, the guard half a swing after the rioter; nobody takes damage, nothing enters combat), then he
        // falls. The guard's "Hold the door!" once per Rally at the first duel.
        std::uint32_t constexpr kStopRunMaxMs = 4000;
        std::uint32_t constexpr kStopDuelMs = 4000;
        std::uint32_t constexpr kStopSwingMs = 1200;
        float constexpr kStopReachYd = 1.2f;
        float constexpr kStopArriveSlackYd = 0.8f;          // arrived within kStopReachYd + this of his guard
        std::uint32_t constexpr kStopDespawnGraceMs = 6000; // the corpse lies this long after the latest fall
        float constexpr kEntryRingInnerYd = 1.f;            // the entry's clearance is 2.0 yd (re-measured)
        float constexpr kEntryRingOuterYd = 1.5f;
        // A wave rioter's health (HANDOFF s10, STAGE-D6 rioter waves A, user 2026-12-06): heroic is about halved for
        // every rescued count below this (sized to bot throughput); normal and the hard mode keep the full body.
        std::uint32_t constexpr kRioterFullHealthRescued = StockadeRework::kHardModeThreshold;     // 9
        float constexpr kRioterFewGuardsHealthFactor = 0.5f;

        // BT2 Smoke Bomb (the stock Smoke Bomb changed: no stun)
        std::uint32_t constexpr kSmokeCastMs = 1500;
        std::uint32_t constexpr kSmokeFirstMs = 8000;
        std::uint32_t constexpr kSmokeEveryMs = 15000;
        float constexpr kCloudRadiusYd = 5.f;
        inline constexpr NH<std::uint32_t> kCloudLifeMs{ 25000, 0 };    // 0: until a Flurry clears it (heroic)
        std::uint32_t constexpr kCloudForeverMs = 3600000;              // the registry's life of a heroic cloud
        std::uint32_t constexpr kCloudCeiling = 40;         // rule 48: live clouds (40 x 79 sq yd is 4x the hall)
        std::uint32_t constexpr kCloudFadeLookMs = 1000;    // a cleared cloud's stalker plays its poof, then goes
        inline constexpr NH<float> kBurstPct{ 8.f, 15.f };  // to everyone, unavoidable
        inline constexpr NH<float> kChokePct{ 10.f, 20.f }; // a tick inside, every 2 s
        std::uint32_t constexpr kChokeTickMs = 2000;
        float constexpr kChokeMissPct = 50.f;               // players inside miss half their attacks and spells
        float constexpr kShroudedTakenPct = 75.f;           // he takes 75% less inside
        std::uint32_t constexpr kSmokePollMs = 500;         // Choking and Shrouded are kept up this often
        std::uint32_t constexpr kSmokeAuraMs = 1500;        // ... and fall off this long after leaving

        // BT3 Into the smoke: every 15 s between bombs (normal below 50%, heroic from the pull)
        std::uint32_t constexpr kDashFirstMs = kSmokeFirstMs + kSmokeEveryMs / 2;  // 15.5 s: halfway between bombs
        std::uint32_t constexpr kDashEveryMs = kSmokeEveryMs;
        float constexpr kDashBelowPct = 50.f;
        float constexpr kDashSpeedYdPerS = 20.f;
        std::uint32_t constexpr kDashTimeoutMs = 2000;
        // Rule 42 (RB-66): the beats held by a dash come no sooner than this after it starts (the queue's busy time).
        std::uint32_t constexpr kDashBusyMs = 1000;

        // BT4 Out of the Smoke
        std::uint32_t constexpr kMarkFirstMs = 20000;
        std::uint32_t constexpr kMarkEveryMs = 20000;
        std::uint32_t constexpr kMarkWarnMs = 2000;
        std::uint32_t constexpr kMarkStepMs = 1500;         // heroic: the marks are struck in turn
        float constexpr kMarkRadiusYd = 4.f;
        inline constexpr NH<float> kMarkPct{ 40.f, 60.f };  // Physical + Weakened (tank row on the tank)
        std::uint32_t constexpr kMarksCeiling = 20;         // rule 48: marks in one cast (the 20th at 400 s)
        float constexpr kBehindYd = 2.f;                    // he steps out this far past the marked spot
        float constexpr kSmokeHitRadiusYd = 1.f;            // the no-warning hit on a marked player in smoke
        std::uint32_t constexpr kSmokeHitMs = 100;          // ... lands at once (one registry tick)

        // BT5 heroic: a rioter that reaches a cloud vanishes and strikes as BT4 (s7 #28 A: no Weakened)
        float constexpr kAmbushPct = 60.f;
        std::uint32_t constexpr kAmbushWarnMs = kMarkWarnMs;
        std::uint32_t constexpr kAmbushCooldownMs = 8000;   // a rioter that came out of the smoke waits this long
        std::uint32_t constexpr kAmbushPollMs = 250;
        std::uint32_t constexpr kAmbushCeiling = 12;        // rule 48: rioters in the smoke at once

        // BT6 Flurry
        std::uint32_t constexpr kFlurryWindupMs = 1500;
        std::uint32_t constexpr kFlurryMs = 3000;
        std::uint32_t constexpr kFlurryTickMs = 500;
        std::uint32_t constexpr kFlurryTicks = kFlurryMs / kFlurryTickMs;  // 6: 60% / 90% on the tank in all
        float constexpr kFlurryConeDeg = 90.f;              // s7 #24 A
        float constexpr kFlurryLengthYd = 8.f;
        inline constexpr NH<float> kFlurryPct{ 10.f, 15.f };    // every 0.5 s to anyone in it
        std::uint32_t constexpr kFlurryEveryMs = 12000;
        std::uint32_t constexpr kFlurryHeroicFirstMs = 12000;
        float constexpr kFlurryBelowPct = 50.f;             // normal
        std::uint32_t constexpr kFlurryAfterHalfMs = 0;     // normal: the first one as soon as he crosses 50%
        float constexpr kFlurryReachYd = 1.5f;              // the tank tick's combat reach slack (InFrontalCone)

        // The cast queue's priorities (higher first) and the retry of a refused bar (rule 15).
        std::uint8_t constexpr kPriorityLastRally = 5;
        std::uint8_t constexpr kPriorityRally = 4;
        std::uint8_t constexpr kPrioritySmoke = 3;
        std::uint8_t constexpr kPriorityFlurry = 2;
        std::uint8_t constexpr kPriorityDash = 1;
        std::uint32_t constexpr kRetryMs = 1000;

        // The hall (s10 #20): a strike's "behind" spot, a dash's stop and a rioter's return stay inside this disc
        // (the mesh floor reaches 14.5 to 16.6 yd from the center, NAVMESH 5).
        float constexpr kHallFloorRadiusYd = 15.f;
        // Rule 51: z is the vmap floor; the mesh at the hall's middle is -35.12, the DB floor -35.19.
        float constexpr kHallFloorZ = -35.19f;

        static_assert(kRallyCastMs >= StockadeRework::kWarningFloorMs, "rule 24: the Rally's warning");
        static_assert(kSmokeCastMs >= StockadeRework::kWarningFloorMs, "rule 24: the Smoke Bomb's warning");
        static_assert(kMarkWarnMs >= StockadeRework::kWarningFloorMs, "rule 24: the mark's warning");
        static_assert(kAmbushWarnMs >= StockadeRework::kWarningFloorMs, "rule 24: the ambush's warning");
        static_assert(kFlurryWindupMs >= StockadeRework::kWarningFloorMs, "rule 24: the Flurry's wind-up");
        static_assert(kFlurryTicks * kFlurryTickMs == kFlurryMs, "the Flurry's ticks fill its 3 s");
        static_assert(kCloudLifeMs.normal < 2 * kSmokeEveryMs, "two clouds at most on normal (25 s life, every 15 s)");
    }

    // The hall's center: the spot he runs to at the pull (s10 #20) and the disc's center.
    StockadeRework::Point3 constexpr kHallFightSpot{ 105.1f, -106.1f, Tune::kHallFloorZ, 4.20f };
    std::uint32_t constexpr kPointRunOut = 1;       // MovePoint id of the run out
    std::uint32_t constexpr kPointDash = 2;         // MoveCharge id of a dash

    // ----------------------------------------------------------------------------------------------------------------
    // BT1 waves
    // ----------------------------------------------------------------------------------------------------------------

    // The rioters a Rally calls before the door's stop: normal 6; heroic 6 plus one per earlier Rally (the Last Rally
    // counts as one), no design cap.
    constexpr std::uint32_t WaveWant(Mode mode, std::uint32_t priorRallies)
    {
        return Tune::kWaveBase + (HeroicValues(mode) ? Tune::kWaveGrowthHeroic * priorRallies : 0u);
    }

    struct Wave
    {
        std::uint32_t want = 0;         // before the stop
        std::uint32_t stopped = 0;      // held at the door (one per three rescued guards)
        std::uint32_t coming = 0;       // through to the group
        bool ceiling = false;           // the heroic technical ceiling cut it (logged)
    };

    // SP BT1: "6 less 1 per 3 rescued" (normal); heroic "6 plus 1 per Rally before this one, no cap, less 1 per 3
    // guards". All 12: 2, 3, 4, 5 on heroic at 10, 35, 60 and 85 s; 2 on normal.
    constexpr Wave WaveFor(Mode mode, std::uint32_t priorRallies, std::uint32_t rescuedCount)
    {
        Wave w;
        w.want = WaveWant(mode, priorRallies);
        if (w.want > Tune::kWaveCeiling)
        {
            w.want = Tune::kWaveCeiling;
            w.ceiling = true;
        }
        w.stopped = std::min(w.want, StockadeRework::RioterStopCount(std::min(rescuedCount,
            StockadeRework::kHostageCount)));
        w.coming = w.want - w.stopped;
        return w;
    }

    // A wave rioter's health (STAGE-D6 rioter waves A): normal as built (600); heroic 3,750 below 9 rescued guards,
    // 7,500 from 9 to 12; the hard mode always 7,500 (it arms only at 9 or more, and its stream is the package's).
    constexpr std::uint32_t RioterHealth(Mode mode, std::uint32_t rescuedCount)
    {
        std::uint32_t const full = StockadeRework::Health::kStockadeRioter.Get(HeroicValues(mode));
        if (mode != Mode::Heroic || rescuedCount >= Tune::kRioterFullHealthRescued)
            return full;
        return std::uint32_t(float(full) * Tune::kRioterFewGuardsHealthFactor + 0.5f);
    }

    // Riled after one more Rally survived: normal capped at 3, heroic uncapped up to the technical ceiling.
    struct RiledStep
    {
        std::uint32_t stacks = 0;
        bool ceiling = false;           // the heroic technical ceiling held it (logged)
    };

    constexpr RiledStep NextRiled(Mode mode, std::uint32_t current)
    {
        std::uint32_t const cap = Tune::kRiledCap.Get(HeroicValues(mode));
        if (cap)
            return { std::min(current + 1, cap), false };
        if (current + 1 > Tune::kRiledCeiling)
            return { Tune::kRiledCeiling, true };
        return { current + 1, false };
    }

    // PT1 door duel (ruling A): the run is over when he reached his guard or ran out of time.
    constexpr bool StopRunOver(bool arrived, std::uint32_t runMs)
    {
        return arrived || runMs >= Tune::kStopRunMaxMs;
    }

    // The swings started by `duelMs` into the duel: beats every half swing, the rioter on even beats (0, 1.2 s, ...),
    // the guard on odd ones (0.6 s, 1.8 s, ...); none at or past the duel's end (he falls then).
    constexpr std::uint32_t DuelBeatsDue(std::uint32_t duelMs)
    {
        std::uint32_t const half = Tune::kStopSwingMs / 2;
        std::uint32_t const last = (Tune::kStopDuelMs - 1) / half + 1;
        return std::min(duelMs / half + 1, last);
    }

    constexpr bool DuelBeatIsGuard(std::uint32_t beat)
    {
        return beat % 2 == 1;
    }

    constexpr bool DuelOver(std::uint32_t duelMs)
    {
        return duelMs >= Tune::kStopDuelMs;
    }

    // The summon lives through the longest run, the duel and the corpse's grace.
    constexpr std::uint32_t StoppedDespawnMs()
    {
        return Tune::kStopRunMaxMs + Tune::kStopDuelMs + Tune::kStopDespawnGraceMs;
    }

    // "Hold the door!" once per Rally: rallies count from 1, 0 is "none yet".
    constexpr bool HoldDoorYellDue(std::uint32_t rally, std::uint32_t lastYelledRally)
    {
        return rally != 0 && rally != lastYelledRally;
    }

    // The spawn point of the i-th rioter of a wave: around the entry on the hall side of his door (8 on a 1 yd ring,
    // 8 more on a 1.5 yd ring between them, the rest at the entry itself; the entry has 2.0 yd of clearance).
    inline Vec2 RioterSpot(std::uint32_t i)
    {
        Vec2 const entry = StockadeRework::kRioterEntry.XY();
        if (i < 8)
            return DungeonKit::Advance(entry, float(i) * DungeonKit::kTwoPi / 8.f, Tune::kEntryRingInnerYd);
        if (i < 16)
            return DungeonKit::Advance(entry, (float(i - 8) + 0.5f) * DungeonKit::kTwoPi / 8.f,
                Tune::kEntryRingOuterYd);
        return entry;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BT4 marks
    // ----------------------------------------------------------------------------------------------------------------

    // The marks of Out of the Smoke's cast `castIndex` (0-based): normal 1; heroic 1 plus one per earlier cast, no
    // design cap (the fifth, at 100 s, is every player), held at the technical ceiling.
    constexpr std::uint32_t MarkCount(Mode mode, std::uint32_t castIndex)
    {
        if (!HeroicValues(mode))
            return 1;
        return std::min<std::uint32_t>(1 + castIndex, Tune::kMarksCeiling);
    }

    constexpr bool MarkCeilingReached(Mode mode, std::uint32_t castIndex)
    {
        return HeroicValues(mode) && 1 + castIndex > Tune::kMarksCeiling;
    }

    // The marks on players and the ones past them (HM9: the package's guards; heroic: dropped).
    struct MarkSplit
    {
        std::uint32_t onPlayers = 0;
        std::uint32_t extra = 0;
    };

    constexpr MarkSplit SplitMarks(std::uint32_t marks, std::uint32_t players)
    {
        std::uint32_t const on = std::min(marks, players);
        return { on, marks - on };
    }

    // The k-th mark (0-based) is struck this long after the cast starts.
    constexpr std::uint32_t StrikeDelayMs(std::uint32_t k)
    {
        return Tune::kMarkWarnMs + k * Tune::kMarkStepMs;
    }

    // Inside the hall's floor disc (the strike, dash and return spots; rule 44).
    inline bool OnHallFloor(Vec2 p)
    {
        return DungeonKit::Distance(p, StockadeRework::kHamhockHallCenter) <= Tune::kHallFloorRadiusYd;
    }

    // Where he steps out for a strike on `spot` (rule 44, NAVMESH 7 "behind the spot", re-measured on the hall: 91%
    // of the 2 yd steps past a player stay on the mesh): `kBehindYd` past the spot on the line from `from` (his spot
    // when the strike lands), else beside it (left, right), else the spot itself; each candidate kept only on the
    // hall's floor disc. Never nullopt.
    inline Vec2 StrikeSpot(Vec2 from, Vec2 spot)
    {
        float facing = DungeonKit::BearingTo(from, spot);
        if (DungeonKit::Distance(from, spot) < 0.1f)
            facing = 0.f;
        Vec2 const candidates[] = {
            DungeonKit::Advance(spot, facing, Tune::kBehindYd),
            DungeonKit::Advance(spot, facing + DungeonKit::kPi / 2.f, Tune::kBehindYd),
            DungeonKit::Advance(spot, facing - DungeonKit::kPi / 2.f, Tune::kBehindYd),
        };
        for (Vec2 const& c : candidates)
            if (OnHallFloor(c))
                return c;
        return spot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BT2 / BT3 / BT6 clouds
    // ----------------------------------------------------------------------------------------------------------------

    struct CloudSpot
    {
        std::uint32_t id = 0;
        Vec2 at;
        float radius = Tune::kCloudRadiusYd;
    };

    inline bool InsideCloud(CloudSpot const& c, Vec2 p)
    {
        return DungeonKit::Distance(c.at, p) <= c.radius;
    }

    inline bool InsideAnyCloud(std::vector<CloudSpot> const& clouds, Vec2 p)
    {
        for (CloudSpot const& c : clouds)
            if (InsideCloud(c, p))
                return true;
        return false;
    }

    // BT3: the cloud nearest `from` (by its center); nullopt with no cloud.
    inline std::optional<std::size_t> NearestCloud(std::vector<CloudSpot> const& clouds, Vec2 from)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < clouds.size(); ++i)
        {
            float const d = DungeonKit::Distance(from, clouds[i].at);
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // Does the cone (apex, facing radians, full angle in degrees, length) touch the circle (center, radius)? The
    // circle's center in the cone's arc within length + radius, or the circle reaching either edge, or the apex.
    inline bool ConeTouchesCircle(Vec2 apex, float facing, float coneDeg, float length, Vec2 center, float radius)
    {
        float const d = DungeonKit::Distance(apex, center);
        if (d <= radius)
            return true;
        if (d > length + radius)
            return false;
        float diff = DungeonKit::BearingTo(apex, center) - facing;
        while (diff > DungeonKit::kPi)
            diff -= DungeonKit::kTwoPi;
        while (diff < -DungeonKit::kPi)
            diff += DungeonKit::kTwoPi;
        float const half = coneDeg * DungeonKit::kPi / 360.f;
        if (std::fabs(diff) <= half)
            return true;
        for (float const side : { facing + half, facing - half })
            if (DungeonKit::SegmentDistance(apex, DungeonKit::Advance(apex, side, length), center) <= radius)
                return true;
        return false;
    }

    // BT6 heroic: the ids of every cloud the Flurry's cone touches now.
    inline std::vector<std::uint32_t> CloudsTouchedBy(Vec2 apex, float facing, std::vector<CloudSpot> const& clouds)
    {
        std::vector<std::uint32_t> out;
        for (CloudSpot const& c : clouds)
            if (ConeTouchesCircle(apex, facing, Tune::kFlurryConeDeg, Tune::kFlurryLengthYd, c.at, c.radius))
                out.push_back(c.id);
        return out;
    }

    // The cloud a new bomb replaces when the live ones are at the technical ceiling: the oldest (lowest id).
    inline std::optional<std::uint32_t> CloudOverCeiling(std::vector<CloudSpot> const& clouds)
    {
        if (clouds.empty() || clouds.size() < Tune::kCloudCeiling)
            return std::nullopt;
        std::uint32_t oldest = clouds.front().id;
        for (CloudSpot const& c : clouds)
            oldest = std::min(oldest, c.id);
        return oldest;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The beat clock (RB-17) and the health thresholds
    // ----------------------------------------------------------------------------------------------------------------

    // The next due of a beat that fired late: never sooner than half a period from now.
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    // BT3 normal: the first dash slot (15.5 s + 15 s x n, halfway between bombs) at or after `now`.
    constexpr std::uint64_t DashSlotAtOrAfter(std::uint64_t now)
    {
        if (now <= Tune::kDashFirstMs)
            return Tune::kDashFirstMs;
        std::uint64_t const n = (now - Tune::kDashFirstMs + Tune::kDashEveryMs - 1) / Tune::kDashEveryMs;
        return Tune::kDashFirstMs + n * Tune::kDashEveryMs;
    }

    // Health thresholds crossed downward, each once per pull, highest first (D6's 50% and the package's).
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

    // ----------------------------------------------------------------------------------------------------------------
    // The leash (s10 #20): Hamhock's hall; his chamber and its door are not on it (a radius about his spawn could not
    // tell them apart, NAVMESH 7: the chamber's farthest floor 17.9 yd, the hall's nearest 18.1 yd).
    // ----------------------------------------------------------------------------------------------------------------
    inline bool LeashHolds(Vec2 p, float z)
    {
        return StockadeRework::BazilArena().Contains(p, z);
    }
}

#endif
