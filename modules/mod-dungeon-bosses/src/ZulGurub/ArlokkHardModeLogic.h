/*
 * mod-dungeon-bosses, Zul'Gurub D5H: High Priestess Arlokk's hard mode, Bethekk (heroic only).
 * The pure, host-testable part (no engine headers; tests/zg_arlokk_hard_mode_test.cpp). WP-D5H owns this file.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priestess Arlokk", "Hard mode" (rulings 104, 106-108) and the
 * Build spec rows AR6, AR12-AR18 (HM columns); HANDOFF section 3.7.5 and section 3.5 rule 32. Phase 1 is D5's heroic
 * with the endless pack (ruling 106), the bigger burst and the 5% raid hit of every dead prowler; phase 2 begins at
 * her first death: Bethekk takes the body at full health, the Marks hide from the Gaze in moving Shrouds, the Feast
 * kills a Mark when the Gaze fills, Rend Flesh swaps the tanks.
 *
 * What lives here: the ids (the slice 215870-215899, creature 301452, text groups 14-17, registry tags 305, 308,
 * 309), Tune (every number, rule 12), the pure rules (the endless pack's clock, the Marks' pick, the Gaze, the Feast's
 * Mark, the Shroud's spot, the phase 2 beats, the rule 20 numbers).
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_ARLOKK_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_ARLOKK_HARD_MODE_LOGIC_H

#include "ArlokkLogic.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ZgArlokkHardMode
{
    using ZulGurubRework::IdRange;
    using ZgArlokk::Spot;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_ARLOKK;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "arlokkhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creature sits at the top of the boss's
    // range (ArlokkLogic.h kHardModeCreatureFirst: 301452-301456 are D5H's).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsArlokkHardMode;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/arlokk_hard_mode.py; its test pins them) ----

    enum Spells : std::uint32_t
    {
        SPELL_BETHEKK_LOOK      = kSpellSlice.first + 0,    // AR17 the loa's red ghost aura on the panther (look only)
        SPELL_MARK_RED          = kSpellSlice.first + 1,    // AR14 Mark of Bethekk, the first color (31 s)
        SPELL_MARK_BLUE         = kSpellSlice.first + 2,    // AR14 ... the second
        SPELL_MARK_GREEN        = kSpellSlice.first + 3,    // AR14 ... the third
        SPELL_FEAST             = kSpellSlice.first + 4,    // AR15 the Feast: an outright kill (lethal strike)
        SPELL_FED               = kSpellSlice.first + 5,    // AR15 Fed: +25% damage done a stack, the whole fight
        SPELL_SHROUD_TELL       = kSpellSlice.first + 6,    // AR16 the Shroud's bait on its player (2 s warning)
        SPELL_SHROUD_LOOK       = kSpellSlice.first + 7,    // AR16 the cloud on its helper (darkshade, look only)
        SPELL_SHROUD_HIT        = kSpellSlice.first + 8,    // AR16 the cloud's tick on the unmarked (resolve copy)
        SPELL_SHROUD_MARK_HIT   = kSpellSlice.first + 9,    // AR16 the cloud's tick on a Mark hiding in it (6%)
        SPELL_REND              = kSpellSlice.first + 10,   // AR17 Rend Flesh: the stacking bleed on Bethekk's tank
        SPELL_PACK_DEATH        = kSpellSlice.first + 11,   // AR12 HM: a dead prowler's 5% to the whole raid
        SPELL_GAZE_MIRROR       = kSpellSlice.first + 12,   // AR13 the Gaze as her aura's stack count (the fallback)
    };
    std::uint32_t constexpr kSpellCount = 13;

    // The Marks' colors, one spell each (VR AR14: CatMark red, blue, green); more Marks than colors reuse them.
    inline constexpr std::array<std::uint32_t, 3> kMarkSpells{ { SPELL_MARK_RED, SPELL_MARK_BLUE, SPELL_MARK_GREEN } };

    // ---- creatures ----
    enum Creatures : std::uint32_t
    {
        NPC_SHROUD = ZgArlokk::kHardModeCreatureFirst + 0,     // 301452 Shroud of Bethekk: the cloud's helper (look)
    };
    std::uint32_t constexpr kCreatureCount = 1;

    // Bethekk's look (_visuals.py DISPLAY_BETHEKK 15013 at BETHEKK_OBJECT_SCALE 1.5: the display row's x2 makes the
    // panther x3, "the loa takes the body"). The same body: her name, loot, kill credit and lockout stay Arlokk's.
    std::uint32_t constexpr kDisplayBethekk = 15013;
    float constexpr kBethekkScale = 1.5f;

    // ---- texts (rule 35: D5's groups 0-13 stay; this WP's groups are its own rev) ----
    enum Texts : std::uint8_t
    {
        TEXT_BETHEKK_RISES  = ZgArlokk::kLastText + 1,  // 14 "You have freed nothing. Bethekk hunts now, and Bethekk
                                                        //    sees." (yell)
        TEXT_GAZE_NARROWS   = ZgArlokk::kLastText + 2,  // 15 "Bethekk's eyes narrow." (emote, the Gaze at 75)
        TEXT_FEAST          = ZgArlokk::kLastText + 3,  // 16 "Bethekk feasts on $n!" (emote)
        TEXT_MARKS_PASS     = ZgArlokk::kLastText + 4,  // 17 "Bethekk's gaze turns to new prey." (emote, AR14)
    };
    std::uint8_t constexpr kFirstText = TEXT_BETHEKK_RISES;
    std::uint8_t constexpr kLastText = TEXT_MARKS_PASS;

    // ---- registry tags (Arlokk's block 290-309, tag = 290 + AR - 1; D5H owns 302-309). AR13, AR14, AR15 and AR17 are
    // no registry shapes; the Shroud takes AR16's 305 and the spares 308 (its bait) and 309 (the Marks' cover). ----
    std::uint32_t constexpr TAG_SHROUD = 305;           // AR16 the cloud: a lasting Zone for everyone not marked
    std::uint32_t constexpr TAG_SHROUD_BAIT = 308;      // AR16 the 2 s carry on its player
    std::uint32_t constexpr TAG_SHROUD_COVER = 309;     // AR16 the newest cloud as the Marks' lasting Stack point

    enum class Phase : std::uint8_t
    {
        Arlokk,     // phase 1: D5's heroic, the endless pack
        Bethekk,    // phase 2: from her first death to the kill
    };

    inline char const* PhaseName(Phase p)
    {
        return p == Phase::Bethekk ? "bethekk" : "arlokk";
    }

    // ---- tuning (rule 12) ----

    namespace Tune
    {
        // Health per player (Build spec HM column; HANDOFF section 3.6): 300,000 for Arlokk (6.0 million at 20), then
        // Bethekk at 180,000 (3.6 million) on a full bar.
        std::uint32_t constexpr kHealthPerPlayer = 300000;
        std::uint32_t constexpr kBethekkHealthPerPlayer = 180000;

        // AR18 HM: the hard enrage at 8:00 from the pull (D5's +300% aura through the EnrageMs hook).
        std::uint32_t constexpr kEnrageMs = 480000;

        // AR6 HM, the endless pack (ruling 106): 1 prowler per 10 players every 10 s for the whole of phase 1, the
        // hunt included, one at a time over the 10 s (9 a cycle at 20). Never below the heroic's cycle count (hard
        // mode at least heroic): a cycle whose heroic pack (1 per 3, one more a cycle) is larger shortens the gap.
        // Rule 26: at most kAliveCap alive (D5's cap); a spawn on the cap waits for the next gap.
        std::uint32_t constexpr kEndlessPerK = 10;
        std::uint32_t constexpr kEndlessEveryMs = 10000;
        std::uint32_t constexpr kEndlessFirstMs = 2000;     // the first comes when D5's first would (kPackFirstMs)
        std::uint32_t constexpr kAliveCap = ZgArlokk::Tune::kPackCap;

        // AR12 HM: the burst at 50% (heroic 40%), and every prowler that dies deals 5% to everyone fighting.
        float constexpr kBurstPct = 50.f;
        float constexpr kPackDeathPct = 5.f;

        // AR14 the Marks: 1 per 7 (3 at 20), never her tank, passed to new players every 30 s (the aura lasts 1 s
        // longer, rule 31); a Mark the Feast killed passes at once (designer question 4).
        std::uint32_t constexpr kMarkPerK = 7;
        std::uint32_t constexpr kMarkPassMs = 30000;
        std::uint32_t constexpr kMarkAuraMs = kMarkPassMs + 1000;

        // AR13 the Gaze: 0 to 100; each beat +1 for every Mark standing in the open, +0.25 for every Mark inside a
        // Shroud (kept in quarters); it never falls; the emote once at 75; the Feast at 100, then back to 0.
        std::uint32_t constexpr kGazeMax = 100;
        std::uint32_t constexpr kGazeQuartersPerPoint = 4;
        std::uint32_t constexpr kGazeOpenQuarters = 4;
        std::uint32_t constexpr kGazeHiddenQuarters = 1;
        std::uint32_t constexpr kGazeWarnAt = 75;

        // AR15 the Feast: she leaps to the Mark (0.5 s) and kills them; Fed +25% damage done a stack for the rest of
        // the fight. Rule 26: Fed stops at 10 stacks (a Feast every 34 s at the fastest: 10 is past any 2 min phase).
        std::uint32_t constexpr kFeastLeapMs = 500;
        float constexpr kFedPct = 25.f;
        std::uint32_t constexpr kFedCap = 10;

        // AR16 the Shroud of Bethekk: every 15 s (the first as phase 2 opens) a random unmarked player (not her tank)
        // carries it for 2 s, then a 10 yd cloud lands where they stand for 20 s: 6% Shadow a second to everyone
        // inside, Marks included. The bots' carrier takes it to a spot 15 yd from her (Bait), off the other clouds.
        std::uint32_t constexpr kShroudEveryMs = 15000;
        std::uint32_t constexpr kShroudWarnMs = 2000;
        std::uint32_t constexpr kShroudMs = 20000;
        std::uint32_t constexpr kShroudTickMs = 1000;
        float constexpr kShroudRadiusYd = 10.f;
        float constexpr kShroudPct = 6.f;
        float constexpr kShroudFromBossYd = 15.f;
        float constexpr kShroudSpacingYd = 10.f;    // the bots' spot stays this far from a live cloud (the cover moves)
        float constexpr kShroudEdgeYd = 2.f;        // rule 19: the spot this far inside the plaza's outline
        float constexpr kShroudPreferYd = 3.f;      // the bots' drop spot tolerance
        std::uint32_t constexpr kShroudAngles = 24; // the bots' spot search round her

        // AR17 Rend Flesh: a stack on Bethekk's tank every 5 s, 2% of the tank row a second a stack, each stack
        // refreshing 10 s; the bots swap at 3 (a tank's stacks are gone by its next turn). Rule 26: 10 stacks at most.
        std::uint32_t constexpr kRendEveryMs = 5000;
        float constexpr kRendTickPct = 2.f;
        std::uint32_t constexpr kRendMs = 10000;
        std::uint32_t constexpr kRendSwapStacks = 3;
        std::uint32_t constexpr kRendCap = 10;

        float constexpr kZToleranceYd = ZgArlokk::Tune::kStrikeZToleranceYd;
    }

    // ---- pure rules ----

    using ZgArlokk::PerK;

    // AR14: the Marks of phase 2.
    inline std::uint32_t MarkCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kMarkPerK);
    }

    // AR6 HM: the gap between two endless prowlers in a cycle: 10 s / (1 per 10), shortened so the cycle's 45 s bring
    // at least the heroic's pack of that cycle (PackCount, heroic). Never 0.
    inline std::uint32_t EndlessIntervalMs(std::uint32_t clamped, std::uint32_t cycle)
    {
        std::uint32_t const endless = Tune::kEndlessEveryMs / PerK(clamped, Tune::kEndlessPerK);
        std::uint32_t const heroic = ZgArlokk::PackCount(clamped, true, cycle);
        std::uint32_t const fit = heroic ? ZgArlokk::Tune::kCycleMs / heroic : endless;
        return std::max<std::uint32_t>(1, std::min(endless, fit));
    }

    // The endless prowlers one whole cycle brings at that gap (the clock runs on across cycles).
    inline std::uint32_t EndlessPerCycle(std::uint32_t clamped, std::uint32_t cycle)
    {
        return ZgArlokk::Tune::kCycleMs / EndlessIntervalMs(clamped, cycle);
    }

    // AR13: the Gaze, kept in quarter points (a hidden Mark adds 0.25 a beat).
    struct GazeStep
    {
        std::uint32_t value = 0;    // whole points after the beat
        bool warned = false;        // crossed 75 on this beat (once per fill)
        bool full = false;          // at 100 (the Feast is due)
    };

    class GazeTrack
    {
    public:
        static constexpr std::uint32_t kFullQuarters = Tune::kGazeMax * Tune::kGazeQuartersPerPoint;

        GazeStep Beat(std::uint32_t open, std::uint32_t hidden)
        {
            std::uint64_t const add = std::uint64_t(open) * Tune::kGazeOpenQuarters
                + std::uint64_t(hidden) * Tune::kGazeHiddenQuarters;
            _quarters = std::uint32_t(std::min<std::uint64_t>(kFullQuarters, _quarters + add));
            GazeStep step;
            step.value = Value();
            if (!_warned && step.value >= Tune::kGazeWarnAt)
            {
                _warned = true;
                step.warned = true;
            }
            step.full = Full();
            return step;
        }

        // The Feast: back to 0, the 75 emote armed again.
        void Reset()
        {
            _quarters = 0;
            _warned = false;
        }

        // `.dbtest zg arlokkhm gaze <n>`: the bar at n points (the 75 emote counts as given at or past it).
        void Set(std::uint32_t points)
        {
            _quarters = std::min(points, Tune::kGazeMax) * Tune::kGazeQuartersPerPoint;
            _warned = Value() >= Tune::kGazeWarnAt;
        }

        std::uint32_t Value() const { return _quarters / Tune::kGazeQuartersPerPoint; }
        std::uint32_t Quarters() const { return _quarters; }
        bool Full() const { return _quarters >= kFullQuarters; }

    private:
        std::uint32_t _quarters = 0;
        bool _warned = false;
    };

    // The beats a Gaze from 0 takes to fill with `open` Marks in the open and `hidden` in a Shroud (0: never).
    inline std::uint32_t BeatsToFill(std::uint32_t open, std::uint32_t hidden)
    {
        std::uint32_t const per = open * Tune::kGazeOpenQuarters + hidden * Tune::kGazeHiddenQuarters;
        return per ? (GazeTrack::kFullQuarters + per - 1) / per : 0;
    }

    // AR15: the Feast's Mark: one in the open if there is one (at random among them), else one hidden; never a dead
    // one. `rand(n)` returns [0, n).
    struct MarkView
    {
        bool alive = false;
        bool hidden = false;
    };

    template <class Rand>
    std::optional<std::size_t> PickFeast(std::vector<MarkView> const& marks, Rand&& rand)
    {
        std::vector<std::size_t> open;
        std::vector<std::size_t> hidden;
        for (std::size_t i = 0; i < marks.size(); ++i)
            if (marks[i].alive)
                (marks[i].hidden ? hidden : open).push_back(i);
        std::vector<std::size_t> const& from = open.empty() ? hidden : open;
        if (from.empty())
            return std::nullopt;
        return from[std::size_t(rand(std::uint32_t(from.size())))];
    }

    // AR14: who takes the Marks at a pass. Never her tank (the caller leaves her victim out); new players first, in
    // tiers: a damage dealer or healer not marked now, one marked now, a tank-spec player not marked now, one marked
    // now; at random inside a tier. Returns the candidates' indices, at most `n`.
    struct MarkCandidate
    {
        bool tankSpec = false;
        bool markedNow = false;
    };

    template <class Rand>
    std::vector<std::size_t> PickMarks(std::vector<MarkCandidate> const& candidates, std::uint32_t n, Rand&& rand)
    {
        std::array<std::vector<std::size_t>, 4> tiers;
        for (std::size_t i = 0; i < candidates.size(); ++i)
            tiers[(candidates[i].tankSpec ? 2u : 0u) + (candidates[i].markedNow ? 1u : 0u)].push_back(i);
        std::vector<std::size_t> out;
        for (std::vector<std::size_t>& tier : tiers)
        {
            for (std::size_t i = tier.size(); i > 1; --i)
                std::swap(tier[i - 1], tier[std::size_t(rand(std::uint32_t(i)))]);
            for (std::size_t idx : tier)
            {
                if (out.size() >= n)
                    return out;
                out.push_back(idx);
            }
        }
        return out;
    }

    // AR16: the bots' spot for a Shroud: on the circle kShroudFromBossYd round her, on the plaza's floor (kShroudEdgeYd
    // inside its outline, off the pillars: rule 19) and kShroudSpacingYd from every live cloud; the one nearest the
    // carrier (the shortest carry). nullopt: none fits (the carrier lands it where they stand).
    inline std::optional<Spot> ShroudSpot(Spot const& boss, Spot const& carrier, std::vector<Spot> const& live)
    {
        std::optional<Spot> best;
        float bestD = 1e9f;
        for (std::uint32_t i = 0; i < Tune::kShroudAngles; ++i)
        {
            float const a = 2.f * 3.14159265f * float(i) / float(Tune::kShroudAngles);
            Spot const s{ boss.x + Tune::kShroudFromBossYd * std::cos(a),
                boss.y + Tune::kShroudFromBossYd * std::sin(a) };
            if (!ZgArlokk::InPlaza(s.x, s.y) || ZgArlokk::PlazaEdgeDistance(s.x, s.y) < Tune::kShroudEdgeYd
                || ZgArlokk::NearPillar(s.x, s.y))
                continue;
            bool clear = true;
            for (Spot const& c : live)
                if (ZgArlokk::Dist2d(s.x, s.y, c.x, c.y) < Tune::kShroudSpacingYd)
                    clear = false;
            if (!clear)
                continue;
            float const d = ZgArlokk::Dist2d(s.x, s.y, carrier.x, carrier.y);
            if (d < bestD)
            {
                bestD = d;
                best = s;
            }
        }
        return best;
    }

    // ---- the beats of phase 2 (rule 30: the table in the report and the test), ms after Bethekk rose ----

    // The n-th Shroud's bait (its cloud lands kShroudWarnMs later and stands kShroudMs).
    inline std::uint32_t ShroudBaitAt(std::uint32_t n)
    {
        return n * Tune::kShroudEveryMs;
    }

    // Whether a cloud stands `ms` after Bethekk rose (the cover is continuous once the first lands).
    inline bool CoverAt(std::uint32_t ms)
    {
        for (std::uint32_t n = 0; ShroudBaitAt(n) <= ms; ++n)
        {
            std::uint32_t const land = ShroudBaitAt(n) + Tune::kShroudWarnMs;
            if (ms >= land && ms < land + Tune::kShroudMs)
                return true;
        }
        return false;
    }

    // How many clouds stand `ms` after Bethekk rose (one or two: "so one or two stand at a time").
    inline std::uint32_t CloudsAt(std::uint32_t ms)
    {
        std::uint32_t n = 0;
        for (std::uint32_t i = 0; ShroudBaitAt(i) <= ms; ++i)
        {
            std::uint32_t const land = ShroudBaitAt(i) + Tune::kShroudWarnMs;
            if (ms >= land && ms < land + Tune::kShroudMs)
                ++n;
        }
        return n;
    }

    // ---- rule 20: the endless pack against the bots' measured rate ----

    // Prowlers the bots kill in one 45 s cycle at their add rate (ZgArlokk::BotAddDps), all of it on prowlers.
    inline float BotProwlersPerCycle(std::uint32_t damageDealers)
    {
        return ZgArlokk::BotAddDps(damageDealers) * float(ZgArlokk::Tune::kCycleMs) / 1000.f
            / float(ZgArlokk::Tune::kProwlerHealth);
    }
}

#endif
