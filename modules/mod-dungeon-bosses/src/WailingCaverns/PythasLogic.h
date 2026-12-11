/*
 * mod-dungeon-bosses, Wailing Caverns D4: Lord Pythas (3670), the pure rules (no engine headers; host-tested by
 * tests/wailing_caverns_pythas_test.cpp). The fight is boss_lord_pythas_rework.cpp; the data (spells, the three
 * helpers) apps/dbc-tools source/npcs/wailing_caverns/lord_pythas.py and the rev
 * data/sql/updates/pending_db_world/rev_lord_pythas_wailing_caverns.sql (texts, the two rod objects).
 *
 * Spec: docs/dungeons/wailing-caverns-rework.md "## Lord Pythas" (Build spec), "## The Shared Dream"; handoff section
 * 3.5 D4 digest, rules 76-84, the kick table (no kick; Druid's Slumber, the Thunderclap wind-up and the Eye are bars
 * that land; the clap's slow is Magic, a dispel reward), section 3.6, 3.8 (his room), 3.9 rows 1 and 5; s7 #21 A (his
 * 20 yd disc is 70% floor: every circle, cloud and rod spot floor-validated and picked uniformly, the counts kept), #28
 * A, #12 A.
 *
 *   PY1 Thunder on the Third Strike  his swings (landed, or thrown as a Lightning Bolt when nobody is in reach) build
 *                       Gathering Storm; every third starts a Thunderstorm: one 5 yd circle each 0.5 s for 3 s (6),
 *                       within 20 yd of him on floor, 2 of them aimed at players (the tank included), 2 s each, in
 *                       both worlds; 20% (heroic 50%) plus Weakened. Heroic: storm N drops 5 + N circles (in the same
 *                       3 s), twice as many in the dream (the extra are dream only), each leaves 5 s of charged ground
 *                       (20% a second), and he swings 5% faster after every storm. No cap.
 *   PY2 Thunderclap     every 20 s from 10 s: a 2 s wind-up (he stands still; not a swing), then 10 yd round him, 30%
 *                       plus Weakened and a 6 s slow (Magic, a dispel reward). Heroic: Storm Leap first (a Bait on the
 *                       farthest player, he leaps to them), then the clap, 60%; at 10 s and every 30 s.
 *   PY3 The Lightning Rod  Druid's Slumber (2.5 s, never kickable) opens the Dream Portal (1 place) at 15 s and every
 *                       30 s. In the dream the storm hangs as a cloud 20-25 yd from him with the rod under it (a 1 s
 *                       use); planting it wakes the dreamer and stands the rod in the waking world: the next 3 storms
 *                       pour every circle onto it. Heroic: after its third storm it overloads, 15 yd, 3 s, 60% plus
 *                       Weakened, never within 3 s of the Eye.
 *   PY4 Eye of the Storm  heroic, at 25 s and every 30 s: a 2.5 s spin, then 6-25 yd round him, 60% plus Weakened.
 *   PY5 Lightning Bolt  only as a thrown swing (a swing's damage at his victim).
 *   Healing Touch is removed (ruling 35).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_PYTHAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_PYTHAS_LOGIC_H

#include "DungeonKitDreamLogic.h"
#include "DungeonKitMath.h"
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

namespace WailingCavernsPythas
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using WailingCavernsRework::IdSlice;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (section 3.3: spells 219620-219669, creatures 301775-301779, GOs 301549-301550)
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = WailingCavernsRework::kSpellsPythas;
    IdSlice constexpr kCreatureSlice{ 301775, 301779 };
    IdSlice constexpr kGameObjectSlice{ 301549, 301550 };

    enum PythasSpells : std::uint32_t
    {
        SPELL_GATHERING_STORM       = 219620,   // PY1 the stacking buff on him, a stack a swing (SV 90800, a hand glow)
        SPELL_GATHERING_STORM_ORBS  = 219621,   // PY1 from the second stack: the orbs (SV 37)
        SPELL_THUNDERSTORM          = 219622,   // PY1 a circle's landing (resolve copy, Nature)
        SPELL_CHARGED_GROUND        = 219623,   // PY1 heroic: the 5 s ground a circle leaves (resolve copy, Nature)
        SPELL_STORM_STRIKE_LOOK     = 219624,   // look: the strike at a landing (SV 90702), on the circle's disc
        SPELL_THUNDERCLAP           = 219625,   // PY2 the 2 s wind-up bar (a copy of 8147's look, SV 145)
        SPELL_THUNDERCLAP_HIT       = 219626,   // PY2 the clap (resolve copy, Nature)
        SPELL_THUNDERCLAP_SLOW      = 219627,   // PY2 the rider: 6 s, -40% speed, -43% attack speed, Magic
        SPELL_DRUIDS_SLUMBER        = 219628,   // PY3 the 2.5 s portal bar (Shadow, InterruptFlags 0, rule 83)
        SPELL_LIGHTNING_BOLT        = 219629,   // PY5 the thrown swing (a copy of 9532: instant, the swing's damage)
        SPELL_PLANT_THE_ROD         = 219630,   // PY3 a human's 1 s use of the rod in the dream
        SPELL_ROD_PLANTED           = 219631,   // PY3 its hidden 2 s marker (the job's poll)
        SPELL_STORM_CLOUD           = 219632,   // look: the cloud over the rod in the dream (SV 8999) on its stalker
        SPELL_ROD_CHARGE            = 219633,   // look: the planted rod's orbs (SV 37) on its anchor
        SPELL_THE_STORM_NEVER_ENDS  = 219634,   // PY1 heroic: +5% attack speed a stack, a stack a storm, no cap
        SPELL_ROD_OVERLOAD          = 219635,   // PY3 heroic: the 15 yd blast (resolve copy, Nature)
        SPELL_STORM_LEAP            = 219636,   // PY2 heroic: the 1.5 s leap bar (InterruptFlags 0)
        SPELL_STORM_LEAP_LAND       = 219637,   // look: the landing's dust (SV 12500) on him
        SPELL_EYE_OF_THE_STORM      = 219638,   // PY4 heroic: the 2.5 s spin bar (InterruptFlags 0)
        SPELL_EYE_HIT               = 219639,   // PY4 heroic: the donut (resolve copy, Nature)
    };
    std::uint32_t constexpr kSpellCount = 20;       // 219640-219669 spare

    enum PythasCreatures : std::uint32_t
    {
        NPC_ROD_ANCHOR      = 301775,   // the planted rod's foot in the waking world: the orbs, the strikes, the blast
        NPC_STORM_CLOUD     = 301776,   // the cloud's stalker in the dream (phase 2) over the rod
        NPC_STORM_DISC      = 301777,   // a circle's ground: the lightning disc CDI 90832 at DiscScale(radius)
    };

    enum PythasGameObjects : std::uint32_t
    {
        GO_LIGHTNING_ROD    = 301549,   // in the dream: the 1 s use (go_wc_dwell_object, the kit's ObjectJobs)
        GO_PLANTED_ROD      = 301550,   // in the waking world: the rod standing (not usable)
    };

    // The looks the script sets (_visuals.py): the lightning disc (scale = radius / 4.8); the Eye's whirl (emote
    // state).
    std::uint32_t constexpr kDisplayLightningDisc = 90832;  // SHIPPED_LIGHTNING_DISC_DISPLAY
    float constexpr kDiscQuadRadiusYd = 4.8f;               // DISC_QUAD_RADIUS
    std::uint32_t constexpr kEmoteStateWhirlwind = 382;     // VR "PY_EYE emote 382" (night elves have it)

    constexpr float DiscScale(float radiusYd)
    {
        return radiusYd / kDiscQuadRadiusYd;
    }

    // creature_text 3670 (the stock aggro yell is group 0; the rev adds 1-6).
    enum PythasTexts : std::uint8_t
    {
        SAY_AGGRO       = 0,    // stock: "The coils of death will crush you!"
        EMOTE_SLUMBER   = 1,    // "%s tears open a door into the dream. The storm gathers there!"
        SAY_SLUMBER     = 2,    // "Sleep, and see where the storm is born."
        EMOTE_ROD       = 3,    // "A Lightning Rod stands. The storm bends to it!"
        EMOTE_LEAP      = 4,    // "%s leaps at $n!"
        EMOTE_EYE       = 5,    // "%s spins his blade. Get to his feet!"
        SAY_DEATH       = 6,    // "The storm... passes..."
    };

    // Registry tags (drill row 5's block 680-689; row 1's 640-649 are G1-A's framework tags).
    enum PythasTags : std::uint32_t
    {
        TAG_STORM           = 680,  // PY1 a circle in both worlds (phase 3; on the rod while one stands)
        TAG_STORM_DREAM     = 681,  // PY1 heroic: the dream's extra circles (dream only)
        TAG_CHARGED         = 682,  // PY1 heroic: charged ground, 5 s (the circle's world)
        TAG_CLAP            = 683,  // PY2 the clap, a RunOut from him (awake only)
        TAG_LEAP            = 684,  // PY2 heroic: the leap's Bait on the farthest (awake only)
        TAG_EYE             = 685,  // PY4 heroic: the 6-25 yd donut (awake only)
        TAG_OVERLOAD        = 686,  // PY3 heroic: the rod's 15 yd blast (awake only)
        TAG_ROD             = 687,  // PY3 the rod's Use job (the bots' held 1 s Soak, dream only)
        TAG_PORTAL          = 688,  // PY3 the portal's bot Soak (the kit's DreamPortal)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* name;
    };
    inline std::array<DrillTag, 9> constexpr kDrillTags{ {
        { TAG_STORM, "storm" }, { TAG_STORM_DREAM, "storm-dream" }, { TAG_CHARGED, "charged" }, { TAG_CLAP, "clap" },
        { TAG_LEAP, "leap" }, { TAG_EYE, "eye" }, { TAG_OVERLOAD, "overload" }, { TAG_ROD, "rod" },
        { TAG_PORTAL, "portal" },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (Build spec; section 3.6 reference rows 1,300 / 1,290 normal, 4,120 / 4,110 heroic)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // PY1 the swing clock and the storm
        std::uint32_t constexpr kSwingsPerStorm = 3;
        std::uint32_t constexpr kNormalCircles = 6;
        std::uint32_t constexpr kHeroicBaseCircles = 5;         // storm N: 5 + N
        std::uint32_t constexpr kAimedPerStorm = 2;             // "two of the six are aimed at players"
        std::uint32_t constexpr kStormWindowMs = 3000;          // "for 3 sec a new circle appears every 0.5 sec"
        std::uint32_t constexpr kCircleEveryMs = 500;
        std::uint32_t constexpr kCircleEveryFloorMs = 50;       // heroic late storms (30 circles in 3 s = 100 ms)
        float constexpr kCircleRadiusYd = 5.f;
        std::uint32_t constexpr kCircleWarnMs = 2000;
        NH<float> constexpr kCirclePct{ 20.f, 50.f };
        float constexpr kStormDiscYd = 20.f;                    // "at spots within 20 yd of him"
        float constexpr kSameLevelYd = 8.f;                     // a circle's floor within this of his height
        std::uint32_t constexpr kChargedLifeMs = 5000;          // heroic
        std::uint32_t constexpr kChargedTickMs = 1000;
        float constexpr kChargedPct = 20.f;
        std::uint32_t constexpr kHastePctPerStorm = 5;          // heroic: the aura's base points
        std::uint32_t constexpr kHasteStackCeiling = 255;       // the client's stack counter (never reached: no cap)
        std::uint32_t constexpr kLiveDiscCap = 80;              // circle discs alive at once (looks only; logged)

        // PY2 Thunderclap (normal every 20 s; heroic with the leap every 30 s)
        std::uint32_t constexpr kClapWindupMs = 2000;
        float constexpr kClapRadiusYd = 10.f;
        NH<float> constexpr kClapPct{ 30.f, 60.f };
        std::uint32_t constexpr kClapSlowMs = 6000;
        std::uint32_t constexpr kClapFirstMs = 10000;
        NH<std::uint32_t> constexpr kClapEveryMs{ 20000, 30000 };

        // PY2 heroic Storm Leap
        std::uint32_t constexpr kLeapBarMs = 1500;
        float constexpr kLeapOthersYd = 30.f;                   // the Bait: everyone else within this of him
        float constexpr kLeapSpeedXY = 30.f;
        float constexpr kLeapMinSpeedZ = 8.f;
        std::uint32_t constexpr kLeapFlightCapMs = 2500;
        std::uint32_t constexpr kLeapFlightPadMs = 300;

        // PY3 the dream and the rod (places, window, limit and timers: WailingCavernsRework.h
        // kDreamPlans[LORD_PYTHAS], read through FangLordDream.h DreamPlanFor)
        std::uint32_t constexpr kSlumberCastMs = 2500;
        std::uint32_t constexpr kBarRetryMs = 1000;
        std::uint32_t constexpr kRodUseMs = 1000;               // the human's cast; the bots' held Soak matches
        float constexpr kRodUseRangeYd = 8.f;
        float constexpr kRodSoakYd = 3.f;
        std::uint32_t constexpr kRodStorms = 3;                 // "the next 3 Thunderstorms pour every circle onto it"
        float constexpr kRodMinYd = 20.f;                       // the cloud and the rod: 20-25 yd from him
        float constexpr kRodMaxYd = 25.f;
        float constexpr kRodWideMinYd = 15.f;                   // s7 #21 A: widened to 15-30 when none, logged
        float constexpr kRodWideMaxYd = 30.f;
        float constexpr kRodClearYd = 4.f;                      // NM's clearance for the cloud ring
        float constexpr kRodClearHeroicYd = 15.f;               // the overload's whole circle, when the ring has one
        std::uint32_t constexpr kDreamObjectLifeSec = 30;
        std::uint32_t constexpr kPlantedLifeSec = 180;          // the rod's own life (its storms end it first)

        // PY3 heroic overload
        float constexpr kOverloadRadiusYd = 15.f;
        std::uint32_t constexpr kOverloadWarnMs = 3000;
        float constexpr kOverloadPct = 60.f;
        std::uint32_t constexpr kOverloadEyeGapMs = 3000;       // "never within 3 sec of the eye"

        // PY4 heroic Eye of the Storm
        std::uint32_t constexpr kEyeFirstMs = 25000;
        std::uint32_t constexpr kEyeEveryMs = 30000;
        std::uint32_t constexpr kEyeCastMs = 2500;
        float constexpr kEyeInnerYd = 6.f;
        float constexpr kEyeOuterYd = 25.f;
        float constexpr kEyePct = 60.f;

        // PY5 the thrown bolt
        float constexpr kBoltRangeYd = 40.f;

        // The portal (s7 #21 A, D1's rule): the plan's spot while he stands 10-20 yd from it, else the floor point 15
        // yd from him nearest the plan's spot (36 bearings).
        float constexpr kPortalFromHimYd = 15.f;
        float constexpr kPortalPlanMinYd = 10.f;
        float constexpr kPortalPlanMaxYd = 20.f;
        std::uint32_t constexpr kPortalBearings = 36;
        // R-C11 A (user 2026-12-11, CLEAR6; reverses C1 A): the bots' portal Soak is MustMeet, so the named bot goes in
        // by the least time in the hazards instead of holding a fallback outside (run 2, tr-20261211-021317-2: portals
        // taken 0,1,0,0,0,0, the claimant 7 yd off each portal under a storm circle, 31 unchecked haste stacks).
        bool constexpr kPortalMustMeet = true;
        // ...and no storm circle lands over a live portal: an awake circle's center keeps its radius, the bots' portal
        // Soak (DreamPortalSpec::radius, 3 yd) and 1 yd off it while the portal is open (cells: plus the jitter's
        // 0.7 yd). Aimed circles skip a player standing that close. The rod's storms keep the rod (the payoff).
        float constexpr kPortalSoakYd = 3.f;
        float constexpr kStormPortalClearYd = kCircleRadiusYd + kPortalSoakYd + 1.f;
        float constexpr kCellJitterYd = 0.7f;

        // NM: the default cloud and rod spot (bearing 160 from his spawn, 25 yd, clearance 14).
        Vec2 constexpr kRodDefault{ 13.3f, -232.6f };

        std::uint32_t constexpr kLiveHandleCap = 64;
    }

    // Rule 81 (the teaching tier): no normal hit under 1.5 s of warning; the ladder (40% at 2 s).
    static_assert(Tune::kCircleWarnMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kClapWindupMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kCirclePct.normal <= 40.f && Tune::kClapPct.normal <= 40.f);
    // "Two circles and a clap together are 70%; no single failure kills" (normal).
    static_assert(2.f * Tune::kCirclePct.normal + Tune::kClapPct.normal < 100.f);
    // Heroic: "one failure never kills".
    static_assert(Tune::kCirclePct.heroic < 100.f && Tune::kOverloadPct < 100.f && Tune::kEyePct < 100.f);
    static_assert(Tune::kNormalCircles * Tune::kCircleEveryMs == Tune::kStormWindowMs);
    static_assert(Tune::kEyeInnerYd < Tune::kEyeOuterYd);
    static_assert(SPELL_EYE_HIT - SPELL_GATHERING_STORM + 1 == kSpellCount);
    static_assert(kSpellSlice.first == SPELL_GATHERING_STORM && kSpellCount <= kSpellSlice.Size());

    // ----------------------------------------------------------------------------------------------------------------
    // PY1 the swing clock and the storm
    // ----------------------------------------------------------------------------------------------------------------

    // A swing, landed or thrown: the next Gathering Storm stack count; 0 = this was the third: a Thunderstorm starts.
    struct SwingClock
    {
        std::uint32_t swings = 0;           // since the last storm (0-2)

        std::uint32_t OnSwing()
        {
            ++swings;
            if (swings >= Tune::kSwingsPerStorm)
            {
                swings = 0;
                return 0;
            }
            return swings;
        }
    };

    // Storm `n` (1 first) of the pull: its circles in both worlds (normal 6, heroic 5 + n, no cap).
    constexpr std::uint32_t StormCircles(bool heroic, std::uint32_t n)
    {
        return heroic ? Tune::kHeroicBaseCircles + (n ? n : 1u) : Tune::kNormalCircles;
    }

    // Heroic: as many again in the dream only ("twice as many circles in the dream").
    constexpr std::uint32_t DreamExtraCircles(bool heroic, std::uint32_t bothWorlds)
    {
        return heroic ? bothWorlds : 0u;
    }

    // The gap between two circles: 0.5 s while the storm fits its 3 s window, closer when it grows (heroic).
    constexpr std::uint32_t CircleEveryMs(std::uint32_t count)
    {
        if (!count)
            return Tune::kCircleEveryMs;
        std::uint32_t const fit = Tune::kStormWindowMs / count;
        std::uint32_t const every = fit < Tune::kCircleEveryMs ? fit : Tune::kCircleEveryMs;
        return every > Tune::kCircleEveryFloorMs ? every : Tune::kCircleEveryFloorMs;
    }

    // Which circles of a storm are aimed at players: `aimed` distinct indices of `count`, uniform (RB-103: a partial
    // Fisher-Yates over all indices). `rand(n)` returns [0, n).
    template <class Rand>
    std::vector<bool> AimedCircles(std::uint32_t count, std::uint32_t aimed, Rand&& rand)
    {
        std::vector<bool> out(count, false);
        std::vector<std::uint32_t> idx(count);
        for (std::uint32_t i = 0; i < count; ++i)
            idx[i] = i;
        std::uint32_t const take = aimed < count ? aimed : count;
        for (std::uint32_t i = 0; i < take; ++i)
        {
            std::uint32_t const j = i + std::uint32_t(rand(count - i));
            std::swap(idx[i], idx[j]);
            out[idx[i]] = true;
        }
        return out;
    }

    // The heroic swing speed after `storms` storms: his attack time is divided by 1 + 5% x storms (one aura, its
    // amount 5 x stacks: SPELL_AURA_MOD_MELEE_HASTE, Unit::ApplyAttackTimePercentMod).
    constexpr float AttackTimeFactor(std::uint32_t storms)
    {
        return 1.f / (1.f + float(Tune::kHastePctPerStorm) * float(storms) / 100.f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The floor grid (rule 82, s7 #21 A): 1 yd cells of his room polygon with a vmap floor in the z band; the clearance
    // of each (yd to the nearest cell with no floor, or the room's edge); uniform picks over the cells a rule keeps.
    // ----------------------------------------------------------------------------------------------------------------
    struct FloorGrid
    {
        float minX = 0.f;
        float minY = 0.f;
        int w = 0;
        int h = 0;
        std::vector<float> z;           // NaN: no floor
        std::vector<float> clear;       // yd to the nearest no-floor cell (0 on one)

        std::size_t Size() const { return z.size(); }
        bool Has(std::size_t i) const { return i < z.size() && !std::isnan(z[i]); }
        Vec2 Center(std::size_t i) const
        {
            return { minX + float(int(i) % w) + 0.5f, minY + float(int(i) / w) + 0.5f };
        }
        std::optional<std::size_t> IndexOf(Vec2 p) const
        {
            int const cx = int(std::floor(p.x - minX));
            int const cy = int(std::floor(p.y - minY));
            if (cx < 0 || cy < 0 || cx >= w || cy >= h)
                return std::nullopt;
            return std::size_t(cy) * std::size_t(w) + std::size_t(cx);
        }
        std::size_t FloorCount() const
        {
            return std::size_t(std::count_if(z.begin(), z.end(), [](float v) { return !std::isnan(v); }));
        }
    };

    // The chamfer distance (1, sqrt 2) of every cell to the nearest no-floor cell; the grid's border counts as no
    // floor (a cell on the edge has clearance 1 at most). Two passes, O(cells).
    inline void ComputeClearance(FloorGrid& g)
    {
        float constexpr kBig = 1.0e6f;
        float constexpr kDiag = 1.41421356f;
        g.clear.assign(g.z.size(), kBig);
        auto at = [&g](int x, int y) -> float
        {
            if (x < 0 || y < 0 || x >= g.w || y >= g.h)
                return 0.f;
            return g.clear[std::size_t(y) * std::size_t(g.w) + std::size_t(x)];
        };
        for (int y = 0; y < g.h; ++y)
            for (int x = 0; x < g.w; ++x)
            {
                std::size_t const i = std::size_t(y) * std::size_t(g.w) + std::size_t(x);
                if (!g.Has(i))
                {
                    g.clear[i] = 0.f;
                    continue;
                }
                float d = g.clear[i];
                d = std::min(d, at(x - 1, y) + 1.f);
                d = std::min(d, at(x, y - 1) + 1.f);
                d = std::min(d, at(x - 1, y - 1) + kDiag);
                d = std::min(d, at(x + 1, y - 1) + kDiag);
                g.clear[i] = d;
            }
        for (int y = g.h - 1; y >= 0; --y)
            for (int x = g.w - 1; x >= 0; --x)
            {
                std::size_t const i = std::size_t(y) * std::size_t(g.w) + std::size_t(x);
                if (!g.Has(i))
                    continue;
                float d = g.clear[i];
                d = std::min(d, at(x + 1, y) + 1.f);
                d = std::min(d, at(x, y + 1) + 1.f);
                d = std::min(d, at(x + 1, y + 1) + kDiag);
                d = std::min(d, at(x - 1, y + 1) + kDiag);
                g.clear[i] = d;
            }
    }

    // The grid of a room: 1 yd cells over the polygon's box; `floor(center)` answers the vmap floor (nullopt: none) and
    // is asked only for cells inside the polygon. The clearance is computed.
    template <class Floor>
    FloorGrid BuildFloorGrid(std::span<Vec2 const> polygon, Floor&& floor)
    {
        FloorGrid g;
        if (polygon.empty())
            return g;
        float maxX = polygon.front().x;
        float maxY = polygon.front().y;
        g.minX = polygon.front().x;
        g.minY = polygon.front().y;
        for (Vec2 const& v : polygon)
        {
            g.minX = std::min(g.minX, v.x);
            g.minY = std::min(g.minY, v.y);
            maxX = std::max(maxX, v.x);
            maxY = std::max(maxY, v.y);
        }
        g.minX = std::floor(g.minX);
        g.minY = std::floor(g.minY);
        g.w = int(std::ceil(maxX - g.minX));
        g.h = int(std::ceil(maxY - g.minY));
        g.z.assign(std::size_t(g.w) * std::size_t(g.h), std::numeric_limits<float>::quiet_NaN());
        for (std::size_t i = 0; i < g.z.size(); ++i)
        {
            Vec2 const c = g.Center(i);
            if (!DungeonKit::PointInPolygon(polygon, c))
                continue;
            if (std::optional<float> const fz = floor(c))
                g.z[i] = *fz;
        }
        ComputeClearance(g);
        return g;
    }

    // The cells within [minYd, maxYd] of `center` (2D), on floor within `zBand` of `refZ`, with `clearYd` clearance.
    inline std::vector<std::size_t> CellsInRing(FloorGrid const& g, Vec2 center, float minYd, float maxYd, float refZ,
        float zBand, float clearYd)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < g.Size(); ++i)
        {
            if (!g.Has(i) || g.clear[i] < clearYd || std::fabs(g.z[i] - refZ) > zBand)
                continue;
            float const d = DungeonKit::Distance(g.Center(i), center);
            if (d >= minYd && d <= maxYd)
                out.push_back(i);
        }
        return out;
    }

    // One of `cells`, uniform (RB-103), with a uniform jitter inside the cell (`u`, `v` in [0, 1)); nullopt when none.
    template <class Rand>
    std::optional<std::size_t> PickCell(std::vector<std::size_t> const& cells, Rand&& rand)
    {
        if (cells.empty())
            return std::nullopt;
        return cells[std::size_t(rand(std::uint32_t(cells.size())))];
    }

    inline Vec2 Jitter(Vec2 center, float u, float v)
    {
        return { center.x + (u - 0.5f) * 0.98f, center.y + (v - 0.5f) * 0.98f };
    }

    // R-C11 A: may an awake storm circle land at `spot` while the portal stands at `portal` (nullopt: none open)?
    inline bool ClearOfPortal(Vec2 spot, std::optional<Vec2> portal)
    {
        return !portal || DungeonKit::Distance(spot, *portal) >= Tune::kStormPortalClearYd;
    }

    // R-C11 A: drop the cells whose jittered spot could land a circle over the live portal.
    inline void DropCellsNearPortal(FloorGrid const& g, std::vector<std::size_t>& cells, std::optional<Vec2> portal)
    {
        if (!portal)
            return;

        std::erase_if(cells, [&](std::size_t i)
        {
            return DungeonKit::Distance(g.Center(i), *portal) < Tune::kStormPortalClearYd + Tune::kCellJitterYd;
        });
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PY3 the cloud and the rod: the ring (s7 #21 A) and its widening, by step
    // ----------------------------------------------------------------------------------------------------------------
    struct RodRing
    {
        float minYd;
        float maxYd;
        float clearYd;
        char const* name;
    };

    // The steps tried in order: heroic first wants the overload's whole circle on floor; then the 20-25 yd ring with
    // NM's clearance; then the widened 15-30 yd; then the widened ring with no clearance. The first with a cell wins.
    inline std::vector<RodRing> RodRings(bool heroic)
    {
        std::vector<RodRing> out;
        if (heroic)
            out.push_back({ Tune::kRodMinYd, Tune::kRodMaxYd, Tune::kRodClearHeroicYd, "ring-clear15" });
        out.push_back({ Tune::kRodMinYd, Tune::kRodMaxYd, Tune::kRodClearYd, "ring" });
        out.push_back({ Tune::kRodWideMinYd, Tune::kRodWideMaxYd, Tune::kRodClearYd, "wide" });
        out.push_back({ Tune::kRodWideMinYd, Tune::kRodWideMaxYd, 0.f, "wide-noclear" });
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PY3 / PY4 heroic: the overload never lands within 3 s of the Eye (either way)
    // ----------------------------------------------------------------------------------------------------------------

    // The overload wants to land at `wantLandMs`; the Eye lands at `eyeLandMs` (nullopt: none planned). Returns the
    // overload's landing: unchanged when 3 s apart, else 3 s after the Eye.
    constexpr std::uint32_t OverloadLandAt(std::uint32_t wantLandMs, std::optional<std::uint32_t> eyeLandMs)
    {
        if (!eyeLandMs)
            return wantLandMs;
        std::uint32_t const e = *eyeLandMs;
        std::uint32_t const gap = wantLandMs > e ? wantLandMs - e : e - wantLandMs;
        if (gap >= Tune::kOverloadEyeGapMs)
            return wantLandMs;
        return e + Tune::kOverloadEyeGapMs;
    }

    // The Eye wants to start at `wantStartMs`; a pending overload lands at `overloadLandMs`. Returns the Eye's start:
    // unchanged when its landing is 3 s from the overload's, else so that it lands 3 s after it.
    constexpr std::uint32_t EyeStartAt(std::uint32_t wantStartMs, std::optional<std::uint32_t> overloadLandMs)
    {
        if (!overloadLandMs)
            return wantStartMs;
        std::uint32_t const land = wantStartMs + Tune::kEyeCastMs;
        std::uint32_t const o = *overloadLandMs;
        std::uint32_t const gap = land > o ? land - o : o - land;
        if (gap >= Tune::kOverloadEyeGapMs)
            return wantStartMs;
        return o + Tune::kOverloadEyeGapMs - Tune::kEyeCastMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars: one at a time; the portal first (a set piece on a timer), then the clap (heroic: the leap and its
    // clap), then the Eye.
    // ----------------------------------------------------------------------------------------------------------------
    enum class Bar : std::uint8_t
    {
        None,
        Slumber,
        Clap,
        Leap,
        Eye,
    };

    constexpr Bar NextBar(bool heroic, bool slumberDue, bool clapDue, bool eyeDue)
    {
        if (slumberDue)
            return Bar::Slumber;
        if (clapDue)
            return heroic ? Bar::Leap : Bar::Clap;
        if (eyeDue && heroic)
            return Bar::Eye;
        return Bar::None;
    }

    inline char const* BarName(Bar bar)
    {
        switch (bar)
        {
            case Bar::Slumber:
                return "slumber";
            case Bar::Clap:
                return "clap";
            case Bar::Leap:
                return "leap";
            case Bar::Eye:
                return "eye";
            default:
                return "none";
        }
    }

    // The leap's flight: the 2D distance at the jump's speed, padded, capped.
    constexpr std::uint32_t LeapFlightMs(float distYd)
    {
        float const ms = distYd / Tune::kLeapSpeedXY * 1000.f + float(Tune::kLeapFlightPadMs);
        std::uint32_t const out = ms > 0.f ? std::uint32_t(ms) : 0u;
        return out < Tune::kLeapFlightCapMs ? out : Tune::kLeapFlightCapMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The portal spot (s7 #21 A): the plan's (22.0, -238.5), bearing 170 and 15 yd from his spawn, while he stands
    // 10-20 yd from it; else the 36 points 15 yd round him, the nearest to the plan's spot first.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool PlanSpotFits(float himToPlanYd)
    {
        return himToPlanYd >= Tune::kPortalPlanMinYd && himToPlanYd <= Tune::kPortalPlanMaxYd;
    }

    inline std::vector<Vec2> PortalRing(Vec2 him, Vec2 plan)
    {
        std::vector<Vec2> out;
        out.reserve(Tune::kPortalBearings);
        for (std::uint32_t i = 0; i < Tune::kPortalBearings; ++i)
        {
            float const a = float(i) * DungeonKit::kTwoPi / float(Tune::kPortalBearings);
            out.push_back({ him.x + std::cos(a) * Tune::kPortalFromHimYd,
                him.y + std::sin(a) * Tune::kPortalFromHimYd });
        }
        std::stable_sort(out.begin(), out.end(), [plan](Vec2 a, Vec2 b)
        {
            return DungeonKit::Distance(a, plan) < DungeonKit::Distance(b, plan);
        });
        return out;
    }

    // The bearing (degrees, 0-360) of `p` from his spawn: the log's check of NM's "130-190" ring.
    inline float BearingFromSpawnDeg(Vec2 p)
    {
        return DungeonKit::BearingTo(WailingCavernsRework::kPythasSpawn.XY(), p) * 180.f / DungeonKit::kPi;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers (the report's table): the heroic enrage, simulated on the swing clock
    // ----------------------------------------------------------------------------------------------------------------

    // The heroic storms by `untilMs`: his base swing `baseAttackMs`, 5% faster per storm, every third swing a storm.
    // `busyMsPer30` is the time per 30 s he spends casting (no swing lands then; the clock stays ready). Returns the
    // storm count and the last storm's circles.
    struct EnrageSim
    {
        std::uint32_t storms = 0;
        std::uint32_t lastCircles = 0;
        std::uint32_t lastGapMs = 0;        // between the last two storms
    };

    inline EnrageSim SimulateHeroicStorms(std::uint32_t baseAttackMs, std::uint32_t untilMs, std::uint32_t busyMsPer30)
    {
        EnrageSim out;
        double t = 0.0;
        double lastStorm = 0.0;
        SwingClock clock;
        double const busyShare = double(busyMsPer30) / 30000.0;
        while (true)
        {
            double const swing = double(baseAttackMs) * double(AttackTimeFactor(out.storms));
            t += swing / (1.0 - busyShare);
            if (t > double(untilMs))
                break;
            if (clock.OnSwing() == 0)
            {
                ++out.storms;
                out.lastCircles = StormCircles(true, out.storms);
                out.lastGapMs = std::uint32_t(t - lastStorm);
                lastStorm = t;
            }
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode's echo (MutanusFight.h, D9H layer 1 at 60%): Pythas's storm, 6 circles one per 0.5 s, 5 yd, 2 s
    // each, 50% plus Weakened (S:1686). D9H registers its own circles from this; the spell is this slice's circle hit.
    // ----------------------------------------------------------------------------------------------------------------
    struct StormEcho
    {
        std::uint32_t count;
        std::uint32_t everyMs;
        float radiusYd;
        std::uint32_t warnMs;
        float pct;
        bool weakened;
        std::uint32_t spellId;
        std::uint32_t tag;
    };
    StormEcho constexpr kStormEcho{ Tune::kNormalCircles, Tune::kCircleEveryMs, Tune::kCircleRadiusYd,
        Tune::kCircleWarnMs, 50.f, true, SPELL_THUNDERSTORM, TAG_STORM };
}

#endif
