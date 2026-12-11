/*
 * mod-dungeon-bosses, Razorfen Kraul D6: Agathelos the Raging (4422), the pure, host-testable part (no engine
 * headers). Build spec docs/dungeons/razorfen-kraul-rework.md "Agathelos the Raging" (S:782-917, Build spec 896-917),
 * rulings 21-23; handoff .agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md section 3.5 D6 digest,
 * 3.6, 3.8, 3.9 drill row 7 and section 10 (every s7 decision A: #14 the ward door, #24 the stop, #28 the tank's
 * heroic marks, #29 the Sweep and the Gore pick). Tested by tests/razorfen_kraul_agathelos_test.cpp; the DT side is
 * apps/dbc-tools source/npcs/razorfen_kraul/agathelos_the_raging.py (lib/test_razorfen_kraul_agathelos.py pins the
 * two together).
 *
 *   Spells          the WP's ids, inside kSpellsAgathelos (220670-220709)
 *   Tags            drill row 7's block (810-819): the same numbers G1's `razorfen-kraul-shapes` row 7 draws
 *   Tune            NH<> constants, one number per difficulty, straight from the Build spec
 *   Rage            RagePerSec, RampagePct, SeethingPct, RageClock (the bar's pure model: gain, spend, fill)
 *   GoreOutcome     one Gore resolve: each taker's percent, who is marked, whether Rage is spent
 *   SweepOutcome    one Tusk Sweep resolve: the even split, each share raised by its own marks, the tank alone
 *   GoreRing        the Gore spot candidates, 10 to 15 yd round him (floor-validated by the script, rule 82)
 *   SweepCenter     the Sweep's spot: on the tank in front of him
 *   Beats           the Gore and Sweep clocks; heroic from 50% the Sweep rides the Gore
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI rows, Rampage 8285, Left for Dead 8555 and the
 * Enrage 30485 at 25%, are dropped by the S0 rev and replaced here; the door's SmartAI is kept, s7 #14 A).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_AGATHELOS_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_AGATHELOS_LOGIC_H

#include "DungeonKitMath.h"
#include "RazorfenKraulRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace RazorfenKraulAgathelos
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsAgathelos;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_AGATHELOS;

    enum AgathelosSpells : std::uint32_t
    {
        SPELL_AT_SEETHING           = kSpellSlice.first + 0,    // 220670 every 3 s, 1% per 20 Rage (script hit)
        SPELL_AT_RAMPAGE            = kSpellSlice.first + 1,    // 220671 on him: 10 s of 50% faster attacks
        SPELL_AT_RAMPAGE_HIT        = kSpellSlice.first + 2,    // 220672 the Rampage on everyone (script hit)
        SPELL_AT_FRENZY             = kSpellSlice.first + 3,    // 220673 from 25%: the Rage fills twice as fast
        SPELL_AT_GORE_BAR           = kSpellSlice.first + 4,    // 220674 Gore's 3 s bar (must land)
        SPELL_AT_GORE_HIT           = kSpellSlice.first + 5,    // 220675 the taker's hit (script hit, Nature)
        SPELL_AT_GORE_BLEED         = kSpellSlice.first + 6,    // 220676 3% a second for 6 s (refflat periodic)
        SPELL_AT_LUNGE_LOOK         = kSpellSlice.first + 7,    // 220677 the lunge trail on him
        SPELL_AT_SWEEP_BAR          = kSpellSlice.first + 8,    // 220678 Tusk Sweep's 2.5 s bar (must land)
        SPELL_AT_SWEEP_HIT          = kSpellSlice.first + 9,    // 220679 a share of the Sweep (script hit, Nature)
        SPELL_AT_SWEEP_LOOK         = kSpellSlice.first + 10,   // 220680 the swing on him
        SPELL_AT_LEFT_FOR_DEAD      = kSpellSlice.first + 11,   // 220681 normal: the 25 s mark
        SPELL_AT_LEFT_FOR_DEAD_H    = kSpellSlice.first + 12,   // 220682 heroic: the permanent stacking mark
        SPELL_AT_KNOCKDOWN          = kSpellSlice.first + 13,   // 220683 the 2 s knockdown with each mark (a stun)
        // 220684-220709 spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 14;
    static_assert(SPELL_AT_KNOCKDOWN == kSpellSlice.first + kSpellsUsed - 1, "the spell count matches the list");
    static_assert(SPELL_AT_KNOCKDOWN <= kSpellSlice.last, "Agathelos's spells must stay in his slice");

    // The mark per difficulty.
    constexpr std::uint32_t MarkSpell(bool heroic)
    {
        return heroic ? std::uint32_t(SPELL_AT_LEFT_FOR_DEAD_H) : std::uint32_t(SPELL_AT_LEFT_FOR_DEAD);
    }

    // Registry tags: drill row 7's block (handoff section 3.9, 810-819; G1's `razorfen-kraul-shapes` cycle 6 draws
    // 810-813 under the same numbers: kRfkTagAtGore, kRfkTagAtSweep, kRfkTagAtGoreH, kRfkTagAtSweepH in BM
    // MechanicDrill.h). The live fight posts all four (rule 29). The bar ids are the latch's, never registry shapes.
    enum AgathelosTags : std::uint32_t
    {
        TAG_AT_GORE         = 810,  // normal Gore: a one-seat 4 yd Soak, most health first, the marked kept out
        TAG_AT_SWEEP        = 811,  // normal Tusk Sweep: a Soak of 2 on the tank, his facing held
        TAG_AT_GORE_H       = 812,  // heroic Gore: fewest marks, then most health
        TAG_AT_SWEEP_H      = 813,  // heroic Tusk Sweep
        TAG_AT_GORE_BAR     = 814,  // the Gore bar's latch id
        TAG_AT_SWEEP_BAR    = 815,  // the Sweep bar's latch id
        TAG_AT_SWEEP_SPOT   = 816,  // the live Sweep circle in his CleanSpot filter (a heroic Gore keeps off it)
    };
    // Named apart from RazorfenKraulRework::kDrillTagBlock (both namespaces are open in the script).
    inline constexpr std::uint32_t kAtTagFirst = 810;
    inline constexpr std::uint32_t kAtTagLast = 819;

    constexpr std::uint32_t GoreTag(bool heroic)
    {
        return heroic ? std::uint32_t(TAG_AT_GORE_H) : std::uint32_t(TAG_AT_GORE);
    }

    constexpr std::uint32_t SweepTag(bool heroic)
    {
        return heroic ? std::uint32_t(TAG_AT_SWEEP_H) : std::uint32_t(TAG_AT_SWEEP);
    }

    // Text groups (creature_text 4422). Group 0 is the stock frenzy emote (type 16, kept: the spec keeps it); the D6
    // rev adds 1-3 as boss emotes (type 41; he is a boar: no yells).
    enum AgathelosTexts : std::uint8_t
    {
        EMOTE_AT_FRENZY     = 0,    // "%s goes into a frenzy!" (stock)
        EMOTE_AT_GORE       = 1,    // "%s lowers his tusks."
        EMOTE_AT_SWEEP      = 2,    // "%s swings his head wide!"
        EMOTE_AT_RAMPAGE    = 3,    // "%s goes on a rampage!"
    };
    inline constexpr std::uint8_t kTextCount = 4;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (Build spec S:896-917; percents of the reference row: normal level 27 1,644 / 1,655, heroic 4,120 / 4,110)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Rage (the bar on his power bar, the kit's PowerMeter): +4 a second, +8 from 25% health; -30 for each big
        // attack someone takes on purpose (normal: not when every taker is marked); at 100 he Rampages and it empties.
        inline constexpr std::uint32_t kRageMax = 100;
        inline constexpr std::uint32_t kRagePerSec = 4;
        inline constexpr std::uint32_t kRageEnragedPerSec = 8;
        inline constexpr std::uint32_t kRageSpent = 30;
        inline constexpr std::uint32_t kRageTickMs = 1000;
        inline constexpr float kEnrageBelowPct = 25.f;

        // Rampage: normal 30%, +10 for each Rampage in a row with no taken attack between, at most 50; heroic 40%,
        // +20 for each one before it, no cap and no reset (ruling 23). 10 s of 50% faster attacks.
        inline constexpr NH<float> kRampageBasePct{ 30.f, 40.f };
        inline constexpr NH<float> kRampageStepPct{ 10.f, 20.f };
        inline constexpr float kRampageCapNormalPct = 50.f;
        inline constexpr std::uint32_t kRampageHasteMs = 10000;     // the aura's duration (DT pins it)
        inline constexpr std::int32_t kRampageHastePct = 50;        // the aura's attack speed (DT pins it)

        // Seething: every 3 s, 1% per 20 Rage (0-5%), heroic doubled. Unavoidable.
        inline constexpr std::uint32_t kSeethingEveryMs = 3000;
        inline constexpr std::uint32_t kSeethingBandRage = 20;
        inline constexpr NH<float> kSeethingPerBandPct{ 1.f, 2.f };

        // Gore: first at 8 s, then every 20 s; a 4 yd circle 10-15 yd from him, a 3 s bar, then the lunge through it.
        // Taken: 40% (normal; a marked taker double) / 60% + 50% of it per mark (heroic), and a bleed of 3% a second
        // for 6 s. Not taken: nothing is hit, no Rage spent.
        inline constexpr std::uint32_t kGoreFirstMs = 8000;
        inline constexpr std::uint32_t kGoreEveryMs = 20000;
        inline constexpr std::uint32_t kGoreWarnMs = 3000;          // the bar (DT pins it) and the Soak's warning
        inline constexpr float kGoreRadiusYd = 4.f;
        inline constexpr float kGoreMinYd = 10.f;
        inline constexpr float kGoreMaxYd = 15.f;
        inline constexpr float kGoreZYd = 5.f;
        inline constexpr NH<float> kGorePct{ 40.f, 60.f };
        inline constexpr float kBleedPctPerSec = 3.f;               // the bleed's hundredths 300 (DT pins it)
        inline constexpr std::uint32_t kBleedMs = 6000;
        inline constexpr std::uint32_t kBleedTickMs = 1000;
        // The ring the spot is picked on (rule 82: every candidate floor-validated, rim included; W24: the lunge's
        // lane must reach it), 24 bearings on three radii.
        inline constexpr std::uint32_t kGoreBearings = 24;
        inline constexpr float kGoreRingYd[] = { 10.f, 12.5f, 15.f };
        inline constexpr std::uint32_t kGoreRimPoints = 8;
        // The lunge: through the circle to its far rim, a straight scripted run (RazorfenKraulKit::LaneCharge, rule
        // 91).
        inline constexpr float kLungeOverrunYd = kGoreRadiusYd;
        inline constexpr float kLungeRayYd = kGoreMaxYd + kGoreRadiusYd + 2.f;
        inline constexpr float kLungeSpeed = 24.f;                  // yd/s: 19 yd in 0.8 s

        // Tusk Sweep: first at 18 s, then every 20 s; a 2.5 s bar, a 3 yd Soak of 2 on the tank (the drill's 3 yd),
        // his facing held by the bot tank (s7 #29 A). One total split evenly: 60% / 120%; heroic each share + 50% per
        // mark of its taker. The tank alone takes it all and no Rage is spent.
        inline constexpr std::uint32_t kSweepFirstMs = 18000;
        inline constexpr std::uint32_t kSweepEveryMs = 20000;
        inline constexpr std::uint32_t kSweepWarnMs = 2500;         // the bar (DT pins it) and the Soak's warning
        inline constexpr float kSweepRadiusYd = 3.f;
        inline constexpr float kSweepZYd = 5.f;
        inline constexpr std::uint8_t kSweepSeats = 2;
        inline constexpr NH<float> kSweepTotalPct{ 60.f, 120.f };
        // The spot: on the tank while he stands this close, else this far in front of the boar.
        inline constexpr float kSweepTankMaxYd = 10.f;
        inline constexpr float kSweepFrontYd = 5.f;

        // Heroic from 50%: the Gore and the Sweep come together every 20 s (the Sweep rides the Gore's 3 s bar).
        inline constexpr float kTogetherBelowPct = 50.f;

        // Left for Dead: a Gore taker and the tank's Sweep partners. Normal 25 s, a marked taker is hit double and
        // spends no Rage; heroic permanent stacks, +50% each to the next take; the tank marks only from a Gore he
        // takes (s7 #28 A). Each mark knocks down for 2 s.
        inline constexpr std::uint32_t kMarkMs = 25000;             // the normal aura's duration (DT pins it)
        inline constexpr std::uint32_t kKnockdownMs = 2000;         // the stun's duration (DT pins it)
        inline constexpr float kMarkedMultiplier = 2.f;             // normal
        inline constexpr float kPerStackPct = 50.f;                 // heroic: of the base, per mark
        inline constexpr std::uint32_t kStackCeiling = 255;         // the client's counter (rule 48: logged, no cap)

        // The bots (BM-R1 F46, F47): most health first in 10% bands; heroic fewest marks first.
        inline constexpr std::uint8_t kHealthBandPct = 10;

        // Nobody to aim at, no clean spot, a bar that did not start: again in 1 s (rule 15).
        inline constexpr std::uint32_t kRetryMs = 1000;

        // The walk to his stop (R-1-FW m-2): no 1 yd of progress toward it this long (a lost path, a shove off it) and
        // he is placed at the stop and reports AtStop, so the DC's wait for the walk never stalls. The 94 yd walk
        // through the door closes on the stop at his run speed the whole way, so 20 s still is a stuck walk. The
        // instance's own placement on a walk timeout (F-1a) is the backstop for a walk that never calls back.
        inline constexpr std::uint32_t kWalkStuckMs = 20000;

        static_assert(kGoreWarnMs >= RazorfenKraulRework::kWarnFloorMs, "Gore's warning is at least 1.5 s");
        static_assert(kSweepWarnMs >= RazorfenKraulRework::kWarnFloorMs, "the Sweep's warning is at least 1.5 s");
        static_assert(kGoreEveryMs > kGoreWarnMs + 2000, "a Gore ends long before the next one");
        static_assert(kKnockdownMs <= 2000, "the knockdown is inside the 2 s control limit");
        static_assert(kGoreMinYd - kGoreRadiusYd > kSweepRadiusYd, "a Gore circle never covers the boar's feet");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rage
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t RagePerSec(bool enraged)
    {
        return enraged ? Tune::kRageEnragedPerSec : Tune::kRagePerSec;
    }

    constexpr bool Enraged(float healthPct)
    {
        return healthPct < Tune::kEnrageBelowPct;
    }

    // The Rampage's percent. `streak`: normal, the Rampages in a row before this one with no taken attack between;
    // `before`: heroic, every Rampage before this one (no reset).
    constexpr float RampagePct(bool heroic, std::uint32_t streak, std::uint32_t before)
    {
        if (heroic)
            return Tune::kRampageBasePct(true) + Tune::kRampageStepPct(true) * float(before);
        return std::min(Tune::kRampageBasePct(false) + Tune::kRampageStepPct(false) * float(streak),
            Tune::kRampageCapNormalPct);
    }

    // Seething's percent at `rage`: 1% per full 20 (0-5%), heroic doubled.
    constexpr float SeethingPct(bool heroic, std::uint32_t rage)
    {
        return float(std::min(rage, Tune::kRageMax) / Tune::kSeethingBandRage) * Tune::kSeethingPerBandPct(heroic);
    }

    // The bar's pure model (the script's PowerMeter shows the same value): gains per second, spends per taken attack,
    // a fill Rampages and empties it.
    class RageClock
    {
    public:
        std::uint32_t Value() const { return _value; }
        std::uint32_t Streak() const { return _streak; }
        std::uint32_t Rampages() const { return _rampages; }

        // One second of gain. True: the bar filled (the caller Rampages; the bar is already empty).
        bool Gain(bool enraged)
        {
            _value = std::min(_value + RagePerSec(enraged), Tune::kRageMax);
            if (_value < Tune::kRageMax)
                return false;
            _value = 0;
            return true;
        }

        // The percent of the Rampage that just filled; then the counts move on.
        float Rampage(bool heroic)
        {
            float const pct = RampagePct(heroic, _streak, _rampages);
            ++_streak;
            ++_rampages;
            return pct;
        }

        // A taken attack that spends Rage: -30 and the streak is broken.
        void Spend()
        {
            _value = _value > Tune::kRageSpent ? _value - Tune::kRageSpent : 0;
            _streak = 0;
        }

        void Set(std::uint32_t value) { _value = std::min(value, Tune::kRageMax); }

        void Reset()
        {
            _value = 0;
            _streak = 0;
            _rampages = 0;
        }

    private:
        std::uint32_t _value = 0;
        std::uint32_t _streak = 0;
        std::uint32_t _rampages = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Gore and Tusk Sweep resolves
    // ----------------------------------------------------------------------------------------------------------------

    struct Taker
    {
        std::uint64_t id = 0;
        bool tank = false;          // the boss's victim (the Sweep's tank; a tank may take a Gore too)
        bool marked = false;        // normal: Left for Dead on him now
        std::uint32_t stacks = 0;   // heroic: his Left for Dead stacks now
    };

    struct Share
    {
        std::uint64_t id = 0;
        float pct = 0.f;            // of the reference row (the script's RefFlatOn: the tank row on the tank)
    };

    struct Outcome
    {
        std::vector<Share> hits;
        std::vector<std::uint64_t> marks;   // marked (normal: refreshed) and knocked down, after the hits
        bool spendsRage = false;
    };

    // A taker's price: normal double while marked; heroic +50% of the base per mark.
    constexpr float Raised(bool heroic, float base, Taker const& t)
    {
        if (heroic)
            return base * (1.f + Tune::kPerStackPct / 100.f * float(t.stacks));
        return t.marked ? base * Tune::kMarkedMultiplier : base;
    }

    // Gore: every player standing in the circle at the resolve took it (one seat, but nobody is spared for standing in
    // it). Each is marked (the tank too: s7 #28 A). Rage: normal when an unmarked taker was among them, heroic when
    // anyone took it.
    inline Outcome GoreOutcome(bool heroic, std::vector<Taker> const& takers)
    {
        Outcome out;
        for (Taker const& t : takers)
        {
            out.hits.push_back({ t.id, Raised(heroic, Tune::kGorePct(heroic), t) });
            out.marks.push_back(t.id);
            if (heroic || !t.marked)
                out.spendsRage = true;
        }
        return out;
    }

    // Tusk Sweep: one total split evenly among everyone in it, each share raised by its own taker's marks. The tank's
    // own Sweep hits never mark him (normal and heroic, s7 #28 A); his partners are marked. Rage only when two or more
    // share it: normal also needs an unmarked partner (a marked partner spends no Rage), heroic any two.
    inline Outcome SweepOutcome(bool heroic, std::vector<Taker> const& takers)
    {
        Outcome out;
        if (takers.empty())
            return out;
        float const share = Tune::kSweepTotalPct(heroic) / float(takers.size());
        bool unmarkedPartner = false;
        for (Taker const& t : takers)
        {
            out.hits.push_back({ t.id, Raised(heroic, share, t) });
            if (t.tank)
                continue;
            out.marks.push_back(t.id);
            if (!t.marked)
                unmarkedPartner = true;
        }
        out.spendsRage = takers.size() >= 2 && (heroic || unmarkedPartner);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spots
    // ----------------------------------------------------------------------------------------------------------------

    // The Gore candidates round `center` (him): 24 bearings from `startAngle` on each ring radius, the middle ring
    // first. The script keeps the ones whose whole circle is clean floor and whose lunge reaches (rules 82, 88, 89,
    // 91) and picks uniformly among them (rule 27).
    inline std::vector<Vec2> GoreRing(Vec2 center, float startAngle)
    {
        std::vector<Vec2> out;
        float const step = DungeonKit::kTwoPi / float(Tune::kGoreBearings);
        for (float radius : { Tune::kGoreRingYd[1], Tune::kGoreRingYd[0], Tune::kGoreRingYd[2] })
            for (std::uint32_t i = 0; i < Tune::kGoreBearings; ++i)
                out.push_back(DungeonKit::Advance(center, startAngle + step * float(i), radius));
        return out;
    }

    // The rim points a candidate's whole circle is checked on (rule 88: the rim too).
    inline std::vector<Vec2> GoreRim(Vec2 spot)
    {
        std::vector<Vec2> out;
        float const step = DungeonKit::kTwoPi / float(Tune::kGoreRimPoints);
        for (std::uint32_t i = 0; i < Tune::kGoreRimPoints; ++i)
            out.push_back(DungeonKit::Advance(spot, step * float(i), Tune::kGoreRadiusYd));
        return out;
    }

    // The Sweep's spot: on the tank while he stands within 10 yd, else 5 yd in front of the boar.
    inline Vec2 SweepCenter(Vec2 boss, float facing, Vec2 const* tank)
    {
        if (tank && DungeonKit::Distance(boss, *tank) <= Tune::kSweepTankMaxYd)
            return *tank;
        return DungeonKit::Advance(boss, facing, Tune::kSweepFrontYd);
    }

    inline bool InCircle(Vec2 center, float centerZ, float radius, float zYd, Vec2 p, float pz)
    {
        return DungeonKit::Distance(center, p) <= radius && std::fabs(centerZ - pz) <= zYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Beats
    // ----------------------------------------------------------------------------------------------------------------

    // RB-17: a beat is never starved: max(due + period, now + period / 2).
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint64_t period)
    {
        return std::max(due + period, now + period / 2);
    }

    // Heroic from 50%: the Sweep rides every Gore.
    constexpr bool Together(bool heroic, float healthPct)
    {
        return heroic && healthPct < Tune::kTogetherBelowPct;
    }
}

#endif
