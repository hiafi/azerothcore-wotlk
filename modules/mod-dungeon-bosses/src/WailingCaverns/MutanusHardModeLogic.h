/*
 * mod-dungeon-bosses, Wailing Caverns D9H: Wake Him All at Once, Mutanus the Devourer's heroic hard mode, the pure
 * rules (no engine headers; host-tested by tests/wailing_caverns_mutanus_hard_mode_test.cpp). The package is
 * mutanus_hard_mode.cpp (D9's boss_mutanus_the_devourer_rework.cpp builds it at an armed pull through MutanusFight.h
 * and is never edited); the data apps/dbc-tools source/npcs/wailing_caverns/mutanus_hard_mode.py.
 *
 * Spec: docs/dungeons/wailing-caverns-rework.md "### Hard mode" (S:1678-1707) and the Build spec's HM rows
 * (S:1751-1776); handoff section 3.5 D9H digest, 3.7, rules 76-84, s7 #9 A (no evade while a dreamer lives; Mutanus at
 * phase mask 3 for the swallow), #12 A (bots never arm it nor touch a Fragment), drill row 10 (tags 730-739).
 *
 * What D9 does on the hard mode by itself (MutanusLogic.h Tune's hard mode column): 800,000 health, Fed 15% a stack,
 * the lunge 60%, Thundercrack 75%, Terrify 40%, waking thorns 6,000, ectoplasms 15,000. This package adds two layers:
 *
 *   Layer 1, the echoes   each joins at its health threshold and stays on its own timer (20 s; the serpent 10 s),
 *                         staggered so no two land inside the same 2 s (PlanFirstLanding):
 *                           80%  Anacondra's garden: 3 sprouts under players, 5 yd, 2 s, 50% plus Weakened
 *                           60%  Pythas's storm: 6 circles one per 0.5 s, 5 yd, 2 s each, 50% plus Weakened
 *                           40%  Serpentis's Kill Command: a shade pet at a named player, the cone, the circle or
 *                                the lane in turn, 2 s, 50% plus Weakened
 *                           20%  Cobrahn's serpent: Serpent Strike, an 8 yd lane at a random player every 10 s,
 *                                2 s, 60% plus Weakened; it arrives with the swallow
 *                         The numbers are the lords' exported echoes (kGardenEcho, kStormEcho, kKillCommandEcho,
 *                         kSerpentEcho); their hit spells are the lords' own resolve copies.
 *   Layer 2, Swallowed    at 20% (again at every later crossing, RearmAbove): a 3 s pull (the warning; the safe ring
 *   Whole                 already drawn in both worlds), then every player into the dream with no time limit, Mutanus
 *                         at phase mask 3 (D9's SetSwallowed: no portal, thorns or ectoplasms), true size; the
 *                         Disciple holds the way 45 s (his channel; dreamers see him); the safe ground is a circle on
 *                         Naralex's bed, 30 to 8 yd over the 45 s: a blue get-in ring (a Decoy: drawn, never posts)
 *                         and an undrawn burning donut outside it (30% a second, the bots' hard bounds 1 yd inside the
 *                         ring), both re-registered every second (BM donuts stop at ratio 0.75, VR flag 16: the disc is
 *                         what is drawn; the void disc CDI 90927 is the devoured floor). Out of time: 50% to each
 *                         dreamer, everyone woken, he heals to 40% and keeps a stack of Gorged (+25% damage).
 *   The stand-down        (HANDOFF s10 U8 B) after a wipe with the flag armed the Disciple offers to stand it down
 *                         (never to a bot or in combat): StandDownOffered; the next pull is plain heroic and the
 *                         Fragments stay spent (the instance's saved spent bit: no re-arm for the lockout).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_HARD_MODE_LOGIC_H

#include "AnacondraLogic.h"
#include "CobrahnLogic.h"
#include "DungeonKitMath.h"
#include "MutanusLogic.h"
#include "PythasLogic.h"
#include "SerpentisLogic.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace WailingCavernsWakeAll
{
    using DungeonKit::Vec2;
    using WailingCavernsRework::IdSlice;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (section 3.3: spells 219890-219949, creatures 301825-301834, GOs 301557-301559)
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = WailingCavernsRework::kSpellsWakeAll;
    IdSlice constexpr kCreatureSlice{ 301825, 301834 };
    IdSlice constexpr kGameObjectSlice{ 301557, 301559 };     // unused

    enum WakeAllSpells : std::uint32_t
    {
        SPELL_SWALLOW_PULL          = 219890,   // look: the 3 s pull, Death Grip's chain (SV 10906) to each player
        SPELL_HOLD_THE_WAY          = 219891,   // look: the Disciple's 45 s channel (SV 274) while he holds the way out
        SPELL_DEVOURED_FLOOR        = 219892,   // the burning donut's hit (resolve copy, Shadow, 30% a second)
        SPELL_PULLED_OUT            = 219893,   // out of time: 50% to each dreamer (the script's amount; SV 263)
        SPELL_GORGED                = 219894,   // +25% damage done a stack (SV 4056's red State), a failed swallow each
        SPELL_ECHO_GHOST            = 219895,   // look: the ghost (SV 14991) on Cobrahn's serpent echo
        SPELL_SWALLOWED_TIMER       = 219896,   // a 45 s clock debuff on each dreamer (the hold's time left)
    };
    std::uint32_t constexpr kSpellCount = 7;    // 219897-219949 spare

    enum WakeAllCreatures : std::uint32_t
    {
        NPC_NIGHTMARE_SHADE     = 301825,   // echo 3: the shade pet (CDI 10553), a set piece nobody targets
        NPC_NIGHTMARE_SERPENT   = 301826,   // echo 4: Cobrahn's serpent (CDI 4435 under the ghost), nobody targets it
        NPC_DEVOURED_DREAM      = 301827,   // the swallow's danger floor: the void disc CDI 90927 at scale 6.9, phase 2
    };
    // 301828-301834 spare.

    // Registry tags (drill row 10's block 730-739; G1-B's provisional names re-aligned to these).
    enum WakeAllTags : std::uint32_t
    {
        TAG_SAFE_RING       = 730,  // the swallow's blue get-in ring on the bed (a Decoy: drawn, never posts)
        TAG_DEVOURED        = 731,  // the burning donut outside the safe ring (dream only, 30% a second)
        TAG_GARDEN          = 732,  // echo 1: Anacondra's sprouts
        TAG_STORM           = 733,  // echo 2: Pythas's storm
        TAG_KILL_COMMAND    = 734,  // echo 3: the shade's Kill Command (cone, circle or lane)
        TAG_STRIKE          = 735,  // echo 4: Cobrahn's Serpent Strike
        TAG_CRACK_DRILL     = 739,  // drill only: Thundercrack inside the swallow (live: D9's 724, both worlds)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* name;
        bool posted;                // a live fight posts it (rule 29); false: the drill only, or a Decoy
    };

    inline std::array<DrillTag, 7> constexpr kDrillTags{ {
        { TAG_SAFE_RING, "safe-ring", false }, { TAG_DEVOURED, "devoured", true }, { TAG_GARDEN, "garden", true },
        { TAG_STORM, "storm", true }, { TAG_KILL_COMMAND, "kill-command", true }, { TAG_STRIKE, "strike", true },
        { TAG_CRACK_DRILL, "crack-drill", false },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // The echoes (layer 1): the lords' exports, read here once
    // ----------------------------------------------------------------------------------------------------------------
    using WailingCavernsAnacondra::kGardenEcho;
    using WailingCavernsCobrahn::kSerpentEcho;
    using WailingCavernsPythas::kStormEcho;
    using WailingCavernsSerpentis::kKillCommandEcho;

    enum class Echo : std::uint8_t
    {
        Garden,
        Storm,
        KillCommand,
        Serpent,
    };
    std::size_t constexpr kEchoCount = 4;

    struct EchoInfo
    {
        Echo echo;
        char const* name;
        float thresholdPct;         // joins when his health crosses this downward
        std::uint32_t everyMs;      // its own timer
        std::uint32_t warnMs;       // each shape's warning
        std::uint32_t spanMs;       // first landing to last of one firing (the storm's circles)
        float pct;                  // of the reference row (the tank row on the tank)
        std::uint32_t tag;
    };

    std::uint32_t constexpr kEchoEveryMs = 20000;   // S:1685 "on its own 20 sec timer"

    inline std::array<EchoInfo, kEchoCount> constexpr kEchoes{ {
        { Echo::Garden, "garden", 80.f, kEchoEveryMs, kGardenEcho.warnMs, 0, kGardenEcho.pct, TAG_GARDEN },
        { Echo::Storm, "storm", 60.f, kEchoEveryMs, kStormEcho.warnMs, (kStormEcho.count - 1) * kStormEcho.everyMs,
            kStormEcho.pct, TAG_STORM },
        { Echo::KillCommand, "kill-command", 40.f, kEchoEveryMs, kKillCommandEcho.warnMs, 0, kKillCommandEcho.pct,
            TAG_KILL_COMMAND },
        { Echo::Serpent, "strike", 20.f, kSerpentEcho.everyMs, kSerpentEcho.warnMs, 0, kSerpentEcho.pct,
            TAG_STRIKE },
    } };

    constexpr EchoInfo const& InfoOf(Echo e)
    {
        return kEchoes[std::size_t(e)];
    }

    // The spec's numbers (S:1685-1691) against the lords' exports: a change there is a change here.
    static_assert(kGardenEcho.count == 3 && kGardenEcho.radiusYd == 5.f && kGardenEcho.warnMs == 2000
        && kGardenEcho.pct == 50.f && kGardenEcho.weakened);
    static_assert(kStormEcho.count == 6 && kStormEcho.everyMs == 500 && kStormEcho.radiusYd == 5.f
        && kStormEcho.warnMs == 2000 && kStormEcho.pct == 50.f && kStormEcho.weakened);
    static_assert(kKillCommandEcho.warnMs == 2000 && kKillCommandEcho.pct == 50.f && kKillCommandEcho.weakened
        && kKillCommandEcho.coneDeg == 60.f && kKillCommandEcho.coneYd == 20.f && kKillCommandEcho.circleYd == 6.f
        && kKillCommandEcho.laneWidthYd == 6.f && kKillCommandEcho.laneYd == 25.f);
    static_assert(kSerpentEcho.widthYd == 8.f && kSerpentEcho.warnMs == 2000 && kSerpentEcho.pct == 60.f
        && kSerpentEcho.weakened && kSerpentEcho.everyMs == 10000);
    static_assert(kEchoes[0].thresholdPct > kEchoes[1].thresholdPct && kEchoes[1].thresholdPct > kEchoes[2].thresholdPct
        && kEchoes[2].thresholdPct > kEchoes[3].thresholdPct);
    // Every echo's timer divides the 20 s cycle, so a slot planned once stays clear for the fight.
    static_assert(kEchoEveryMs % kSerpentEcho.everyMs == 0);

    // The Kill Command echo's shape of firing `n` (0-based): the cone, the circle, the lane in turn.
    constexpr WailingCavernsSerpentis::PetShape KillCommandShape(std::uint32_t n)
    {
        return kKillCommandEcho.order[n % WailingCavernsSerpentis::kPetCount];
    }

    // The storm's circle `i`: even ones at a player's feet (one not yet aimed at in this storm first), odd ones on a
    // uniform floor spot near the fight (Pythas's mix, rule 82).
    constexpr bool StormCircleAimed(std::uint32_t i)
    {
        return i % 2 == 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (S:1678-1707, Build spec HM rows)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        std::uint32_t constexpr kHealth = WailingCavernsRework::Health::kWakeAll;   // D9 sets it at the pull

        // Layer 2, Swallowed Whole.
        float constexpr kSwallowPct = 20.f;             // with the serpent; again at every later crossing
        std::uint32_t constexpr kPullMs = 3000;         // the scripted pull (the swallow's warning)
        std::uint32_t constexpr kHoldMs = 45000;        // the Disciple holds the way
        float constexpr kSafeStartYd = 30.f;
        float constexpr kSafeEndYd = 8.f;
        std::uint32_t constexpr kStepMs = 1000;         // the ring and the burn are re-registered each second
        float constexpr kBurnPct = 30.f;                // outside the ring, a second
        float constexpr kBurnOuterYd = 50.f;            // past the chamber's far corners from the bed (45 yd)
        float constexpr kBurnZToleranceYd = 10.f;       // the chamber's floor and its rivers
        float constexpr kBoundsInsetYd = 1.f;           // the bots' hard bounds inside the ring (drill row 10)
        float constexpr kPullOutPct = 50.f;             // out of time, to each dreamer
        float constexpr kHealToPct = 40.f;              // he spits Naralex out and heals to this
        std::uint32_t constexpr kGorgedPct = 25;        // a stack per failed swallow
        std::uint32_t constexpr kGorgedCeiling = 255;   // the client's counter (rule 48: a technical ceiling)
        float constexpr kTrueSizeScale = 2.f;           // "his true size" (VR: object scale 2.0)
        std::uint32_t constexpr kEnterPollMs = 1000;    // a fight player not dreaming (a battle res) is taken in

        // The echoes' stagger: no two land inside the same 2 s; planned with half a second of slack for the ticks.
        std::uint32_t constexpr kStaggerGapMs = 2000;
        std::uint32_t constexpr kPlanGapMs = 2500;
        std::uint32_t constexpr kPlanStepMs = 100;
        std::uint32_t constexpr kLookaheadStepMs = 250;
        std::uint32_t constexpr kCycleMs = kEchoEveryMs;

        // Where the echoes' set pieces stand (uniform floor picks, rule 82).
        float constexpr kShadeMinYd = 8.f;              // the shade blinks this far from its named player
        float constexpr kShadeMaxYd = 12.f;
        float constexpr kSerpentMinYd = 20.f;           // the serpent rears this far from the bed
        float constexpr kSerpentMaxYd = 28.f;
        float constexpr kStormAwayYd = 20.f;            // the storm's unaimed circles: within this of him (swallowed:
                                                        // inside the safe ring)
        std::uint32_t constexpr kSpotTries = 32;
        float constexpr kFloorProbeYd = 4.f;

        // The spec's length (S:1682): 640,000 before the swallow at 4,440 effective group DPS (5,550 x 0.8) is 144 s,
        // then 3 s and 36 s for the last 160,000: inside the 45 s hold.
        float constexpr kSpecGroupDps = 5550.f;
        float constexpr kSpecUptime = 0.8f;
    }

    static_assert(Tune::kPlanGapMs >= Tune::kStaggerGapMs);
    static_assert(Tune::kSafeStartYd > Tune::kSafeEndYd && Tune::kSafeEndYd > Tune::kBoundsInsetYd);
    // The burn's donut is never drawn, but its ratio stays on BM's ladder (<= 0.75, VR flag 16) at the start.
    static_assert(Tune::kSafeStartYd / Tune::kBurnOuterYd <= 0.75f);
    static_assert(Tune::kHoldMs % Tune::kStepMs == 0);
    static_assert(Tune::kHealToPct > Tune::kSwallowPct);
    static_assert(float(Tune::kHealth) * Tune::kSwallowPct / 100.f
        / (Tune::kSpecGroupDps * Tune::kSpecUptime) * 1000.f < float(Tune::kHoldMs));
    static_assert(Tune::kHealth >= WailingCavernsRework::Health::kMutanus.heroic);
    // The serpent echo arrives with the swallow (S:1691).
    static_assert(kEchoes[std::size_t(Echo::Serpent)].thresholdPct == Tune::kSwallowPct);

    // ----------------------------------------------------------------------------------------------------------------
    // Swallowed Whole: the safe circle and its clock
    // ----------------------------------------------------------------------------------------------------------------

    // The safe circle's radius `msSinceEntry` after the dream took them: 30 down to 8 yd, linear over the hold.
    constexpr float SafeRadiusAt(std::uint64_t msSinceEntry)
    {
        float const f = msSinceEntry >= Tune::kHoldMs ? 1.f : float(msSinceEntry) / float(Tune::kHoldMs);
        return Tune::kSafeStartYd - (Tune::kSafeStartYd - Tune::kSafeEndYd) * f;
    }

    // The steps of one hold (a ring and a burn each): 45, at 0, 1, ... 44 s.
    std::uint32_t constexpr kSafeSteps = Tune::kHoldMs / Tune::kStepMs;

    enum class SwallowPhase : std::uint8_t
    {
        Idle,       // the waking fight
        Pulling,    // the 3 s pull: the ring drawn in both worlds, nobody burns yet
        Swallowed,  // everyone dreams: the ring shrinks, the burn outside it
    };

    inline char const* SwallowPhaseName(SwallowPhase p)
    {
        switch (p)
        {
            case SwallowPhase::Pulling:
                return "pulling";
            case SwallowPhase::Swallowed:
                return "swallowed";
            default:
                return "idle";
        }
    }

    struct SwallowClock
    {
        SwallowPhase phase = SwallowPhase::Idle;
        std::uint64_t pullAt = 0;
        std::uint64_t entryAt = 0;
        std::uint64_t outAt = 0;
        std::uint64_t nextStepAt = 0;
        std::uint32_t step = 0;         // steps registered this phase

        void Begin(std::uint64_t now)
        {
            phase = SwallowPhase::Pulling;
            pullAt = now;
            entryAt = now + Tune::kPullMs;
            outAt = entryAt + Tune::kHoldMs;
            nextStepAt = now;
            step = 0;
        }

        bool EntryDue(std::uint64_t now) const
        {
            return phase == SwallowPhase::Pulling && now >= entryAt;
        }

        void Enter(std::uint64_t now)
        {
            phase = SwallowPhase::Swallowed;
            entryAt = now;
            outAt = now + Tune::kHoldMs;
            nextStepAt = now;
            step = 0;
        }

        bool OutDue(std::uint64_t now) const
        {
            return phase == SwallowPhase::Swallowed && now >= outAt;
        }

        // A ring (and in the dream a burn) is due now; advances the step.
        bool StepDue(std::uint64_t now)
        {
            if (phase == SwallowPhase::Idle || now < nextStepAt)
                return false;
            if (phase == SwallowPhase::Swallowed && step >= kSafeSteps)
                return false;
            nextStepAt += Tune::kStepMs;
            if (nextStepAt <= now)
                nextStepAt = now + Tune::kStepMs;   // a long tick: never a burst of steps
            ++step;
            return true;
        }

        // The radius of the step registered now (the pull draws the starting ring).
        float RadiusNow(std::uint64_t now) const
        {
            return phase == SwallowPhase::Swallowed ? SafeRadiusAt(now - entryAt) : Tune::kSafeStartYd;
        }

        void End()
        {
            *this = SwallowClock{};
        }
    };

    // Out of time: he heals to 40% (never down to it).
    constexpr float HealToPct(float currentPct)
    {
        return currentPct < Tune::kHealToPct ? Tune::kHealToPct : currentPct;
    }

    // RearmAbove (MutanusFight.h): only the swallow comes again after the heal; the echoes join once and stay.
    constexpr bool RearmsAbove(float pct)
    {
        return pct == Tune::kSwallowPct;
    }

    // The thresholds D9 watches, highest first.
    inline std::vector<float> Thresholds()
    {
        std::vector<float> out;
        for (EchoInfo const& e : kEchoes)
            out.push_back(e.thresholdPct);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The stagger (S:1685 "staggered so no two land inside the same 2 sec")
    // ----------------------------------------------------------------------------------------------------------------

    // One landing window on the 20 s cycle: [start, start + span] (ms, mod the cycle).
    struct Window
    {
        std::uint32_t start = 0;
        std::uint32_t span = 0;
    };

    constexpr std::uint32_t Mod(std::int64_t v, std::uint32_t m)
    {
        std::int64_t const r = v % std::int64_t(m);
        return std::uint32_t(r < 0 ? r + m : r);
    }

    // Two windows on the cycle keep `gap` between them on both sides.
    constexpr bool Separated(Window a, Window b, std::uint32_t gap, std::uint32_t cycle = Tune::kCycleMs)
    {
        std::uint32_t const x = Mod(std::int64_t(b.start) - std::int64_t(a.start), cycle);
        return x >= a.span + gap && std::int64_t(cycle) - std::int64_t(x) >= std::int64_t(b.span) + gap;
    }

    // An echo's windows on the cycle when it lands at `landingMs` (the serpent lands twice a cycle).
    struct EchoWindows
    {
        std::array<Window, 2> w{};
        std::size_t n = 0;
    };

    inline EchoWindows WindowsAt(Echo e, std::uint64_t landingMs)
    {
        EchoInfo const& info = InfoOf(e);
        EchoWindows out;
        for (std::uint32_t at = 0; at < Tune::kCycleMs && out.n < out.w.size(); at += info.everyMs)
            out.w[out.n++] = { Mod(std::int64_t(landingMs + at), Tune::kCycleMs), info.spanMs };
        return out;
    }

    inline std::vector<Window> WindowsOf(Echo e, std::uint64_t landingMs)
    {
        EchoWindows const ew = WindowsAt(e, landingMs);
        return std::vector<Window>(ew.w.begin(), ew.w.begin() + std::ptrdiff_t(ew.n));
    }

    struct Planned
    {
        std::uint64_t landingMs = 0;
        bool tight = false;         // the plan's 2.5 s gap had no room: the bare 2 s gap (logged)
        bool forced = false;        // no arrangement leaves the rest a slot (logged): clear of the joined or earliest
    };

    // `e` landing at `landingMs` keeps `gap` from every window in `taken`.
    inline bool Fits(Echo e, std::uint64_t landingMs, std::vector<Window> const& taken, std::uint32_t gap)
    {
        EchoWindows const ew = WindowsAt(e, landingMs);
        for (std::size_t i = 0; i < ew.n; ++i)
            for (Window const& o : taken)
                if (!Separated(ew.w[i], o, gap))
                    return false;
        return true;
    }

    // The echoes still to join (`rest`) can each find a slot beside `taken`: each in turn takes the first clear slot
    // on a 250 ms grid, trying every order of them (at most 3! orders of 80 slots: cheap on the map thread). It never
    // says yes to an arrangement it has not built; `taken` is restored on return.
    inline bool Completes(std::vector<Window>& taken, std::vector<Echo> rest, std::uint32_t gap)
    {
        std::sort(rest.begin(), rest.end());
        std::size_t const base = taken.size();
        do
        {
            bool ok = true;
            for (Echo e : rest)
            {
                bool placed = false;
                for (std::uint32_t at = 0; at < Tune::kCycleMs && !placed; at += Tune::kLookaheadStepMs)
                    if (Fits(e, at, taken, gap))
                    {
                        EchoWindows const ew = WindowsAt(e, at);
                        taken.insert(taken.end(), ew.w.begin(), ew.w.begin() + std::ptrdiff_t(ew.n));
                        placed = true;
                    }
                if (!placed)
                {
                    ok = false;
                    break;
                }
            }
            taken.resize(base);
            if (ok)
                return true;
        } while (std::next_permutation(rest.begin(), rest.end()));
        return false;
    }

    // The first landing at or after `earliestMs` whose windows keep the plan's gap from every window `taken` (the
    // joined echoes') and still leave a slot for each echo of `rest` (those not joined yet: the serpent's two windows
    // a cycle can be boxed out by a careless earlier pick), searched over one cycle; then the same with the bare 2 s
    // gap; then the first slot clear of the joined ones, else the earliest (forced, logged). Every timer divides the
    // cycle, so a slot clear once stays clear for the fight.
    inline Planned PlanFirstLanding(Echo e, std::uint64_t earliestMs, std::vector<Window> const& taken,
        std::vector<Echo> const& rest = {})
    {
        std::vector<Window> scratch = taken;
        for (std::uint32_t gap : { Tune::kPlanGapMs, Tune::kStaggerGapMs })
            for (std::uint64_t t = earliestMs; t < earliestMs + Tune::kCycleMs; t += Tune::kPlanStepMs)
            {
                if (!Fits(e, t, taken, gap))
                    continue;
                EchoWindows const ew = WindowsAt(e, t);
                scratch.insert(scratch.end(), ew.w.begin(), ew.w.begin() + std::ptrdiff_t(ew.n));
                bool const ok = Completes(scratch, rest, gap);
                scratch.resize(taken.size());
                if (ok)
                    return { t, gap < Tune::kPlanGapMs, false };
            }
        for (std::uint64_t t = earliestMs; t < earliestMs + Tune::kCycleMs; t += Tune::kPlanStepMs)
            if (Fits(e, t, taken, Tune::kStaggerGapMs))
                return { t, true, true };
        return { earliestMs, true, true };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks (rule 27 uniform, rule 82 floor-validated by the caller)
    // ----------------------------------------------------------------------------------------------------------------

    // A candidate uniform over the area of the annulus [r0, r1] round `center` from two uniform numbers in [0, 1).
    inline Vec2 AnnulusCandidate(Vec2 center, float r0, float r1, float u, float v)
    {
        float const r = std::sqrt(r0 * r0 + std::clamp(u, 0.f, 1.f) * (r1 * r1 - r0 * r0));
        float const a = std::clamp(v, 0.f, 1.f) * 2.f * 3.14159265f;
        return { center.x + std::cos(a) * r, center.y + std::sin(a) * r };
    }

    inline Vec2 DiscCandidate(Vec2 center, float r, float u, float v)
    {
        return AnnulusCandidate(center, 0.f, r, u, v);
    }

    // `k` distinct indices of `n`, uniform (a partial Fisher-Yates); `below(m)` returns a uniform integer in [0, m).
    template <class Below>
    std::vector<std::size_t> PickDistinct(std::size_t n, std::size_t k, Below&& below)
    {
        std::vector<std::size_t> idx(n);
        for (std::size_t i = 0; i < n; ++i)
            idx[i] = i;
        std::size_t const take = std::min(n, k);
        for (std::size_t i = 0; i < take; ++i)
        {
            std::size_t const j = i + std::size_t(below(n - i));
            std::swap(idx[i], idx[j]);
        }
        idx.resize(take);
        return idx;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The stand-down (HANDOFF s10 U8 B, 2026-12-09): after a wipe with the hard mode armed the Disciple offers to stand
    // it down (never to a bot, never in combat); the next pull is a plain heroic one (D9 sends the plain verdict, so
    // the instance leaves the loot bit off and slot 9 alone). "The Fragments stay spent": the instance sets a saved
    // spent bit at the stand-down, and while it is set "Wake him all at once." is not offered again (WakeAllOffered)
    // for the rest of the lockout. Only the GM's `.dbtest wailing reset` and `fragments` clear it.
    // ----------------------------------------------------------------------------------------------------------------
    // The Disciple's menu actions (npc_naralex_awakening_rework.cpp kActionWake / kActionWakeAll / kActionStandDown are
    // INFO_DEF + 1, + 2 and + 3). Offsets from GOSSIP_ACTION_INFO_DEF (ScriptedGossip.h).
    std::uint32_t constexpr kActionWakeAllOffset = 2;
    std::uint32_t constexpr kActionStandDownOffset = 3;

    // The stand-down's option and its confirm box (D9's Disciple menu, a script item: no gossip_menu_option row).
    char constexpr kStandDownText[] = "Stand down. Wake him as before.";
    char constexpr kStandDownBox[] = "Stand down Wake him all at once? The next fight is the heroic Mutanus. The "
        "Fragments are spent: you cannot wake him all at once again.";

    // "Wake him all at once." with the Fragments spent: never (the instance's HardModeOffered and its spent bit).
    constexpr bool WakeAllOffered(bool offered, bool spent)
    {
        return offered && !spent;
    }

    // The spent bit is saved by the instance as one field after the WcSave's (header, 10 states, 10 extras, then
    // this): ParseWcSave reads only its own count and ignores it, and an older save without it reads 0 (not spent).
    // Fold it into WcSave as EXTRA 10 if the save gains a field (the static_assert stops a silent clash).
    static_assert(WailingCavernsRework::kSaveExtraCount == 10, "the spent field follows the WcSave's ten extras");
    std::size_t constexpr kSpentField = WailingCavernsRework::kBossCount + WailingCavernsRework::kSaveExtraCount;

    inline std::string AppendSpent(std::string save, bool spent)
    {
        save += spent ? " 1" : " 0";
        return save;
    }

    // The saved bit, heroic only (the hard mode exists on heroic only); false for a save without the field.
    inline bool ReadSpent(std::string const& save, bool heroic)
    {
        std::vector<std::uint32_t> fields;
        if (!heroic || !DungeonKit::ReadSaveFields(save, WailingCavernsRework::kSaveHeader, kSpentField + 1,
            kSpentField + 1, fields))
            return false;
        return fields[kSpentField] != 0;
    }

    constexpr bool StandDownOffered(bool heroic, std::uint32_t flag, std::uint32_t awakening,
        std::uint32_t mutanusSlot, bool bot, bool inCombat)
    {
        return heroic && flag && awakening == WailingCavernsRework::AWAKE_WAITING
            && mutanusSlot != WailingCavernsRework::State::InProgress
            && mutanusSlot != WailingCavernsRework::State::Done && !bot && !inCombat;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The values against heroic (the hard-mode-at-least-heroic rule): the echoes and the swallow are new; D9's own
    // values are MutanusLogic.h's (its static_asserts). The echoes hit at least as hard as their lords' heroic damage
    // line in the spec's hard mode (50%, the serpent 60%).
    // ----------------------------------------------------------------------------------------------------------------
    static_assert(kGardenEcho.pct >= 50.f && kStormEcho.pct >= 50.f && kKillCommandEcho.pct >= 50.f
        && kSerpentEcho.pct >= 60.f);
    static_assert(WailingCavernsMutanus::Tune::kFedPct.hardMode >= WailingCavernsMutanus::Tune::kFedPct.heroic);
}

#endif
