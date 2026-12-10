/*
 * mod-dungeon-bosses, Wailing Caverns D2: Kresh (3653), the old turtle of the river, the pure, host-testable part (no
 * engine headers). Build spec docs/dungeons/wailing-caverns-rework.md "Kresh" (S:598-733, Build spec 713-733); handoff
 * .agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md section 3.5 D2 digest, 3.6, 3.8 (his corridor),
 * 3.9 drill row 3, section 10 (#14 B: he stays neutral and the group opens the fight; #26 B amended: the window "on his
 * back" is a stun on the stock turtle; #28 A: stun immune; #10 A: the longest ray). Tested by
 * tests/wailing_caverns_kresh_test.cpp; the DT side is apps/dbc-tools source/npcs/wailing_caverns/kresh.py.
 *
 *   Spells          the WP's ids, inside kSpellsKresh (219520-219559)
 *   Tune            NH<> constants, one number per difficulty, straight from the Build spec
 *   LegsFor         heroic Ricochet: slide N has N legs plus the Unbroken legs (technical ceiling logged)
 *   FlipEarned      every leg of the chain ran kFlipRunYd or more
 *   LaneLength      the run from his spot along a bearing: the wall (the engine's collision) or the corridor's edge
 *   PickFarthest    the farthest fight player, nobody in water over 1.5 yd deep (rule 5 as substituted)
 *   PickBaiter      the bots' standing baiter: a ranged damage dealer bot, then the healer bot, then a melee bot
 *   NextSlideDue    every 20 s from a slide's start, and never sooner than kAfterChainMs after the chain's end
 *
 * Mirrored stock code (AGENTS.md credit rule): none (Kresh had no AI, no spells and no texts in stock).
 */

#ifndef MOD_DUNGEON_BOSSES_WC_KRESH_LOGIC_H
#define MOD_DUNGEON_BOSSES_WC_KRESH_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace WcKresh
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (WailingCavernsRework.h; ids.yaml reservation `wailing_caverns`).
    inline constexpr WailingCavernsRework::IdSlice kSpellSlice = WailingCavernsRework::kSpellsKresh;

    enum KreshSpells : std::uint32_t
    {
        SPELL_KR_ANCIENT_SHELL      = kSpellSlice.first + 0,    // 219520 damage taken -50% (normal), SV 94050
        SPELL_KR_ANCIENT_SHELL_H    = kSpellSlice.first + 1,    // 219521 damage taken -75% (heroic), SV 94050
        SPELL_KR_SLIDE_CAST         = kSpellSlice.first + 2,    // 219522 the 2.5 s wind-up bar (must land)
        SPELL_KR_RICOCHET_CAST      = kSpellSlice.first + 3,    // 219523 heroic: a later leg's 1.5 s bar (must land)
        SPELL_KR_SLIDE_HIT          = kSpellSlice.first + 4,    // 219524 the lane's hit (resolve copy, Physical)
        SPELL_KR_SLIDE_LOOK         = kSpellSlice.first + 5,    // 219525 the slide's trail on him (SV 867)
        SPELL_KR_FLIPPED            = kSpellSlice.first + 6,    // 219526 the 8 s window: +100% taken, stun stars
        SPELL_KR_CAVERN_QUAKE       = kSpellSlice.first + 7,    // 219527 an impact's pulse (script hit, Nature)
        SPELL_KR_QUAKE_LOOK         = kSpellSlice.first + 8,    // 219528 the impact's ring and shake (SV 8083)
        SPELL_KR_SPIN_CAST          = kSpellSlice.first + 9,    // 219529 Righting Spin's 2 s bar (usable stunned)
        SPELL_KR_SPIN_HIT           = kSpellSlice.first + 10,   // 219530 the 8 yd circle's hit (resolve copy)
        SPELL_KR_CRUSHING_BITE      = kSpellSlice.first + 11,   // 219531 his swing (script hit, Physical, melee)
        SPELL_KR_CHURNING_WATER     = kSpellSlice.first + 12,   // 219532 heroic: a used lane's tick (resolve copy)
        SPELL_KR_UNBROKEN           = kSpellSlice.first + 13,   // 219533 heroic: +1 leg a stack (stack meter)
        // 219534-219559 spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 14;
    static_assert(SPELL_KR_UNBROKEN == kSpellSlice.first + kSpellsUsed - 1, "the spell count matches the list");
    static_assert(SPELL_KR_UNBROKEN <= kSpellSlice.last, "Kresh's spells must stay in his slice");

    // Registry tags: drill row 3's block (handoff section 3.9, 660-669; G1-B's `wailing-caverns-shapes` program draws
    // the same shapes under the same tags). Every one is posted by the live fight (rule 29).
    enum KreshTags : std::uint32_t
    {
        TAG_KR_SLIDE        = 660,  // the first leg's lane (2.5 s): 40% / 60% and Weakened
        TAG_KR_RICOCHET     = 661,  // heroic: a later leg's lane (1.5 s), re-aimed at the farthest player
        TAG_KR_CHURN        = 662,  // heroic: a used lane lingering 5 s, 20% a second
        TAG_KR_SPIN         = 663,  // Righting Spin: 8 yd on him, 2 s, 30% / 60%, Weakened, a short push
        TAG_KR_BAIT_LINE    = 664,  // the bots' standing baiter line (no marker, no damage; LongestRay drop spot)
    };
    inline constexpr std::uint32_t kTagFirst = 660;
    inline constexpr std::uint32_t kTagLast = 669;

    // Text groups (creature_text 3653, all new boss emotes, type 41; S:684-691).
    enum KreshTexts : std::uint8_t
    {
        EMOTE_KR_SLIDE  = 0,    // "%s pulls into his shell and turns toward $n!"
        EMOTE_KR_FLIP   = 1,    // "%s cracks against the rock and lands on his back!"
        EMOTE_KR_SHORT  = 2,    // "%s thuds to a stop, shell unbroken."
        EMOTE_KR_SPIN   = 3,    // "%s begins to spin upright!"
    };
    inline constexpr std::uint8_t kTextCount = 4;

    // MovementInform id of a leg's charge ("KR" 1).
    inline constexpr std::uint32_t kSlidePointId = 0x4B520001;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (Build spec S:713-733; percents of the reference row: normal level 20 1,300 / 1,290, heroic 4,120 / 4,110)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Ancient Shell: damage taken -50% / -75%, off while he is on his back (the Flipped aura: +100%, double).
        inline constexpr NH<float> kShellTakenPct{ -50.f, -75.f };
        inline constexpr float kFlippedTakenPct = 100.f;

        // Shell Slide: first at 10 s, then every 20 s from a slide's start (the spec's 20 s cycle: 12 s shelled and
        // 8 s on his back = 22 s of full damage per cycle, S:647), never sooner than kAfterChainMs after the chain's
        // end (the heroic chains grow past 20 s). A 2.5 s wind-up (the lane locks at its start), later legs 1.5 s.
        inline constexpr std::uint32_t kSlideFirstMs = 10000;
        inline constexpr std::uint32_t kSlideEveryMs = 20000;
        inline constexpr std::uint32_t kAfterChainMs = 6000;
        inline constexpr std::uint32_t kSlideWindupMs = 2500;
        inline constexpr std::uint32_t kLegWarnMs = 1500;           // heroic later legs (the spec: "1.5 sec ahead")
        inline constexpr std::uint32_t kRetryMs = 1000;             // rule 15: nobody to aim at, or a refused bar
        inline constexpr float kLaneWidthYd = 6.f;
        inline constexpr NH<float> kLanePct{ 40.f, 60.f };          // plus Weakened, the baiter and the tank included
        // The run: a lane is cast out to kRayYd (the channel's longest is 108 yd, NAVMESH); he stops kWallPadYd short
        // of the wall; kFlipRunYd or more cracks him on it (ruling 25: on heroic every leg).
        inline constexpr float kRayYd = 120.f;
        inline constexpr float kWallPadYd = 1.f;
        inline constexpr float kFlipRunYd = 30.f;
        inline constexpr float kMinRunYd = 1.f;                     // shorter: no move (the impact on the spot)
        inline constexpr float kSlideSpeedYdPerSec = 35.f;          // a 52 yd leg takes 1.5 s: "a leg every 3 sec"
        inline constexpr std::uint32_t kArriveSlackMs = 1000;       // a charge that never reports its end

        // Cavern Quake: every impact, everyone in the fight, unavoidable, no Weakened.
        inline constexpr NH<float> kQuakePct{ 5.f, 8.f };

        // The window on his back: 8 s; Righting Spin's 2 s circle (8 yd on him) in its last 2 s.
        inline constexpr std::uint32_t kFlipMs = 8000;
        inline constexpr std::uint32_t kSpinWarnMs = 2000;
        inline constexpr std::uint32_t kSpinAtMs = kFlipMs - kSpinWarnMs;
        inline constexpr float kSpinRadiusYd = 8.f;
        inline constexpr NH<float> kSpinPct{ 30.f, 60.f };          // plus Weakened and a short push
        inline constexpr float kSpinPushYd = 5.f;
        inline constexpr float kSpinPushSpeedXY = 10.f;
        inline constexpr float kSpinPushSpeedZ = 4.f;

        // Crushing Bite: his swing, slow and heavy, about 20% of the tank row (a guess, s7 #29 A: one retune after the
        // clears). The spec names one number; the heroic default of 10% (handoff section 3.6) does not apply.
        inline constexpr NH<float> kBitePct{ 20.f, 20.f };
        inline constexpr std::uint32_t kBiteEveryMs = 3000;         // stock BaseAttackTime 2000: "a slow swing"

        // Heroic Ricochet: slide N has N legs (no cap), plus one leg for good per chain that ended without a flip
        // (Unbroken). Each used lane lingers as Churning Water.
        inline constexpr std::uint32_t kLegCeiling = 16;            // rule 48: a technical ceiling, logged
        inline constexpr std::uint32_t kChurnMs = 5000;
        inline constexpr std::uint32_t kChurnTickMs = 1000;
        inline constexpr float kChurnPct = 20.f;
        inline constexpr std::uint32_t kUnbrokenAuraMax = 99;       // the aura's StackAmount (DT)

        // The bots' standing baiter line: from the pull and after each chain until the next wind-up; the carrier bot
        // stands on the longest free ray, at most kBaitMaxRangeYd out (the healer's 36.5 yd from the tank on him) and
        // kBaitLeadYd beyond the farthest other member (KeepFarthest), so the farthest pick lands on it.
        inline constexpr float kBaitMaxRangeYd = 30.f;
        inline constexpr float kBaitLeadYd = 3.f;
        inline constexpr std::uint32_t kBaitLineMs = 30000;         // its life; renewed while it is live

        // Reassert the shell and Unbroken (rule 25) this often.
        inline constexpr std::uint32_t kReassertMs = 1000;

        // A player in water deeper than this is never aimed at (rule 5 as substituted: wading water is floor).
        inline constexpr float kDeepWaterYd = 1.5f;

        // CLEAR1-DIAG-KRESH: a lane reaches its aim when it runs to within this of them (the body's width).
        inline constexpr float kReachSlackYd = 1.f;
    }

    // Rule 81 (teaching tier): no normal warning under 1.5 s.
    static_assert(Tune::kSlideWindupMs >= WailingCavernsRework::kWarningFloorMs, "the wind-up keeps the 1.5 s floor");
    static_assert(Tune::kSpinWarnMs >= WailingCavernsRework::kWarningFloorMs, "the spin keeps the 1.5 s floor");
    static_assert(Tune::kSpinAtMs + Tune::kSpinWarnMs == Tune::kFlipMs, "the spin lands as the window ends");
    // The spec's ladder (rule 81): 40% at 2.5 s (40% needs 2 s), 30% at 2 s (30% needs 1.5 s).
    static_assert(Tune::kSlideWindupMs >= 2000 && Tune::kSpinWarnMs >= 1500, "the normal hits keep the ladder");
    // One failure cannot chain on normal: the spin comes the window after the slide's impact.
    static_assert(Tune::kSpinAtMs > Tune::kSlideWindupMs, "the spin never overlaps the slide's lane");

    // ----------------------------------------------------------------------------------------------------------------
    // The chain (heroic Ricochet; normal is one leg)
    // ----------------------------------------------------------------------------------------------------------------

    struct LegCount
    {
        std::uint32_t legs = 1;
        bool ceilingHit = false;    // rule 48: the technical ceiling stopped an uncapped count (logged)
    };

    // Slide `slideNumber` (1-based): normal 1 leg; heroic slideNumber + unbroken legs, at most the ceiling.
    constexpr LegCount LegsFor(bool heroic, std::uint32_t slideNumber, std::uint32_t unbroken)
    {
        if (!heroic)
            return { 1, false };
        std::uint32_t const want = std::max<std::uint32_t>(1, slideNumber) + unbroken;
        if (want > Tune::kLegCeiling)
            return { Tune::kLegCeiling, true };
        return { want, false };
    }

    // The flip: every leg of the chain ran kFlipRunYd or more (normal: the one leg). An empty chain never flips.
    inline bool FlipEarned(std::vector<float> const& runs)
    {
        if (runs.empty())
            return false;
        return std::all_of(runs.begin(), runs.end(), [](float run) { return run >= Tune::kFlipRunYd; });
    }

    // The next slide: kSlideEveryMs after this one's start, and no sooner than kAfterChainMs after the chain ended
    // (the spin or the last impact).
    constexpr std::uint64_t NextSlideDue(std::uint64_t startMs, std::uint64_t chainEndMs)
    {
        return std::max<std::uint64_t>(startMs + Tune::kSlideEveryMs, chainEndMs + Tune::kAfterChainMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The lane (his corridor: WailingCavernsRework.h KreshArena, the path's five points 22 yd either side, z -112..-98)
    // ----------------------------------------------------------------------------------------------------------------

    inline constexpr float kArenaStepYd = 0.5f;

    // How far from `from` along `bearing` the corridor holds (sampled every kArenaStepYd up to `length`): `length`
    // when it holds all the way, 0 when `from` itself is off it.
    inline float ArenaRun(DungeonKit::Arena const& arena, Vec2 from, float bearing, float length, float z)
    {
        if (!arena.Contains(from, z))
            return 0.f;
        float inside = 0.f;
        for (float t = kArenaStepYd; t <= length + 1e-3f; t += kArenaStepYd)
        {
            if (!arena.Contains(DungeonKit::Advance(from, bearing, t), z))
                return inside;
            inside = t;
        }
        return length;
    }

    struct Lane
    {
        Vec2 from;
        Vec2 to;            // the lane's far end (the wall, or the corridor's edge)
        float bearing = 0.f;
        float length = 0.f; // the drawn lane
        float run = 0.f;    // how far he slides (length less the wall pad; 0 below kMinRunYd)
        bool atEdge = false; // the corridor's edge stopped it before the wall did
    };

    // The lane from `from` along `bearing`: the wall at `wallYd` (the engine's first collision out to kRayYd) or the
    // corridor's edge, whichever comes first.
    inline Lane LaneFrom(DungeonKit::Arena const& arena, Vec2 from, float bearing, float wallYd, float z)
    {
        Lane lane;
        lane.from = from;
        lane.bearing = bearing;
        float const wall = std::clamp(wallYd, 0.f, Tune::kRayYd);
        float const edge = ArenaRun(arena, from, bearing, wall, z);
        lane.atEdge = edge + 1e-3f < wall;
        lane.length = std::min(wall, edge);
        lane.to = DungeonKit::Advance(from, bearing, lane.length);
        float const run = lane.length - Tune::kWallPadYd;
        lane.run = run >= Tune::kMinRunYd ? run : 0.f;
        return lane;
    }

    // Where he stops: `run` along the lane.
    inline Vec2 SlideEnd(Lane const& lane)
    {
        return DungeonKit::Advance(lane.from, lane.bearing, lane.run);
    }

    // Travel time of a run at the slide's speed, plus the slack before the backstop fires.
    constexpr std::uint32_t SlideMs(float run)
    {
        return std::uint32_t(std::max(0.f, run) / Tune::kSlideSpeedYdPerSec * 1000.f + 0.5f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks
    // ----------------------------------------------------------------------------------------------------------------

    // A player of the fight as the picks see them.
    struct Candidate
    {
        std::uint64_t id = 0;       // the raw guid (ties go to the lowest)
        float distance = 0.f;       // 2D from him
        float waterDepth = 0.f;     // 0 out of water
        bool bot = false;
        bool tank = false;
        bool healer = false;
        bool melee = false;         // a melee damage dealer
        float reach = 0.f;          // the lane's length toward them (PickFarthest only; 0: not measured)
    };

    constexpr bool TooDeep(float waterDepth)
    {
        return waterDepth > Tune::kDeepWaterYd;
    }

    // The lane runs through them: it is no shorter than their distance, less the slack (CLEAR1-DIAG-KRESH).
    constexpr bool Reaches(Candidate const& c)
    {
        return c.reach + Tune::kReachSlackYd >= c.distance;
    }

    // The lane's aim: the farthest player (the tank and the healer included) the lane reaches, nobody in water over
    // 1.5 yd deep; ties to the lowest guid. With nobody reached (a bank or a ledge lip cuts every lane short), the
    // plain farthest, so a lane is always drawn (rule 15). nullopt when nobody qualifies.
    inline std::optional<std::size_t> PickFarthest(std::vector<Candidate> const& candidates)
    {
        bool const anyReached = std::any_of(candidates.begin(), candidates.end(), [](Candidate const& c)
        {
            return !TooDeep(c.waterDepth) && Reaches(c);
        });
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            Candidate const& c = candidates[i];
            if (TooDeep(c.waterDepth) || (anyReached && !Reaches(c)))
                continue;
            if (!best || c.distance > candidates[*best].distance + 1e-3f
                || (std::fabs(c.distance - candidates[*best].distance) <= 1e-3f && c.id < candidates[*best].id))
                best = i;
        }
        return best;
    }

    // The bots' baiter (S:708: "the baiter is a ranged non-tank (lowest GUID)"): bots only; a ranged damage dealer,
    // else the healer (the stand is inside 36.5 yd of the tank on him), else a melee damage dealer; never the tank.
    // `sticky` (the current carrier, 0 for none) keeps the job while it still qualifies in the best tier present.
    inline std::optional<std::size_t> PickBaiter(std::vector<Candidate> const& candidates, std::uint64_t sticky)
    {
        auto tier = [](Candidate const& c) -> int
        {
            if (!c.bot || c.tank || TooDeep(c.waterDepth))
                return -1;
            if (c.healer)
                return 1;
            return c.melee ? 2 : 0;
        };
        int bestTier = -1;
        for (Candidate const& c : candidates)
        {
            int const t = tier(c);
            if (t >= 0 && (bestTier < 0 || t < bestTier))
                bestTier = t;
        }
        if (bestTier < 0)
            return std::nullopt;
        std::optional<std::size_t> pick;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            if (tier(candidates[i]) != bestTier)
                continue;
            if (sticky && candidates[i].id == sticky)
                return i;
            if (!pick || candidates[i].id < candidates[*pick].id)
                pick = i;
        }
        return pick;
    }

    // Righting Spin's push: kSpinPushYd straight away from him (from his spot through the player's; a player on his
    // spot goes along `fallbackBearing`).
    inline Vec2 PushTarget(Vec2 boss, Vec2 player, float fallbackBearing)
    {
        float const bearing = DungeonKit::Distance(boss, player) < 0.05f ? fallbackBearing
            : DungeonKit::BearingTo(boss, player);
        return DungeonKit::Advance(player, bearing, Tune::kSpinPushYd);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers (handoff section 3.6): the window and the cycle
    // ----------------------------------------------------------------------------------------------------------------

    // Full-damage seconds per cycle (S:647): `shelledSec` at the shell's share plus `flippedSec` at double.
    constexpr float FullDamageSeconds(bool heroic, float shelledSec, float flippedSec)
    {
        float const shell = 1.f + Tune::kShellTakenPct(heroic) / 100.f;
        float const flipped = 1.f + Tune::kFlippedTakenPct / 100.f;
        return shelledSec * shell + flippedSec * flipped;
    }
}

#endif
