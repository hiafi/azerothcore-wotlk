/*
 * mod-dungeon-bosses, Wailing Caverns D8: Verdan the Everliving (5775), pure half (no engine headers;
 * tests/wailing_caverns_verdan_test.cpp). Build spec docs/dungeons/wailing-caverns-rework.md "Verdan the Everliving"
 * (S:1417-1577, Build spec 1550-1570; rulings 49-53), handoff section 3.5 D8 digest, 3.6 (numbers), 3.8 (the island),
 * 3.9 row 8 (drill tags 710-719), section 7 #10 A (frontalAims, the scripted tank Spot the fallback), #23 A (the 38 yd
 * technical ceiling while Serpentis lives), #28 A (stun immune; the vine root a Magic dispel for a reward), #29 A
 * (the swing guesses as named constants) and section 10.
 *
 * What lives here: his spell ids (inside WailingCavernsRework::kSpellsVerdan; apps/dbc-tools
 * source/npcs/wailing_caverns/verdan_the_everliving.py declares the same ids), the Living Vine (301805), his text
 * groups, the drill tags G1-B's row 8 reads, every percent and timer (`namespace Tune`, rule 24), the attack cadence
 * (a swing, then a Slam, every third Slam an Earthshaker), Overgrowth (reach, scale, the shake, the caps and the
 * technical ceilings), the Slam cone and the Earthshaker circle on the map plane (the heroic Prune), the tank's aim
 * bearing (the scripted Spot fallback), the heroic vine spots in front of him, the drag's landing and the Lumbering
 * clock.
 *
 * Frame: WoW's map axes (+x north, +y west). His floor is WailingCavernsRework::VerdanArena() (his half of the island
 * cavern, NAVMESH "island"); the east rim (3-15 yd drops at 28-31 yd from him) and the shaft mouth (the way down) stay
 * clear of every spot this file picks (rule 80).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_VERDAN_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_VERDAN_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace WailingCavernsVerdan
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using WailingCavernsRework::kSpellsVerdan;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (219790-219801; verdan_the_everliving.py). 219802-219829 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum VerdanSpells : std::uint32_t
    {
        SPELL_SLAM_CAST         = kSpellsVerdan.first + 0,      // the 2 s arms-up bar (VD_SLAM 94051; must land)
        SPELL_SLAM_HIT          = kSpellsVerdan.first + 1,      // the 90 degree cone's hit (resolve copy, Nature)
        SPELL_EARTHSHAKER_CAST  = kSpellsVerdan.first + 2,      // the 2.5 s fists-up bar (VD_SLAM; must land)
        SPELL_EARTHSHAKER_HIT   = kSpellsVerdan.first + 3,      // the circle's hit (resolve copy, Nature)
        SPELL_SHAKE_HIT         = kSpellsVerdan.first + 4,      // the shake after each Slam and Earthshaker
        SPELL_VINES_HIT         = kSpellsVerdan.first + 5,      // Grasping Vines: a 4 yd circle's hit (VD_VINES)
        SPELL_VINES_ROOT        = kSpellsVerdan.first + 6,      // the 2 s root (Magic: a dispel is a reward)
        SPELL_OVERGROWTH        = kSpellsVerdan.first + 7,      // the stack count on him (DUMMY; the script scales)
        SPELL_FEED_BEAM         = kSpellsVerdan.first + 8,      // heroic: a Living Vine feeds him (VD_FEED channel)
        SPELL_DRAG_BEAM         = kSpellsVerdan.first + 9,      // Lumbering: the drag's vine (VD_DRAG channel)
        SPELL_PRUNE_LOOK        = kSpellsVerdan.first + 10,     // heroic: a vine cut (VD_PRUNE on the vine)
        SPELL_VINE_MARK         = kSpellsVerdan.first + 11,     // heroic: about to be named (3 s, a debuff mark)
    };
    std::uint32_t constexpr kSpellsUsed = 12;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (handoff section 3.3: 301805-301809 are D8's). 301806-301809 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum VerdanCreatures : std::uint32_t
    {
        NPC_LIVING_VINE = 301805,   // heroic: immune to players, rooted, no attacks (CDI 8172 at x2.0)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; he has no stock text)
    // ----------------------------------------------------------------------------------------------------------------
    enum VerdanTexts : std::uint8_t
    {
        EMOTE_SLAM          = 0,    // "%s raises both arms!" (type 41)
        EMOTE_EARTHSHAKER   = 1,    // "%s lifts his fists over his head!" (type 41)
        EMOTE_FED           = 2,    // "The vines feed %s. He grows." (type 41, a catch)
    };

    // The drill tags of G1-B's `wailing-caverns-shapes` row 8 (handoff section 3.9: 710-719). Live: posted by this
    // fight; drill: shaped by G1-B's program.
    std::uint32_t constexpr kTagSlam = 710;         // live + drill: the 90 degree cone on him, the tank included
    std::uint32_t constexpr kTagEarthshaker = 711;  // live + drill: the RunOut from him (8 yd + 1 a stack)
    std::uint32_t constexpr kTagVines = 712;        // live + drill: a 4 yd circle under a named player
    std::uint32_t constexpr kTagVineSpot = 713;     // live + drill (heroic): a named player's spot in his reach
    std::uint32_t constexpr kTagAimSpot = 714;      // live (fallback mode only) + drill: the tank's aim Spot
    std::uint32_t constexpr kTagShake = 715;        // live only: the shake (a registry hit on everyone)
    std::uint32_t constexpr kTagDrag = 716;         // live only: the Lumbering drag (no shape; the log line)

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Section 3.6: normal x2.0 of the spec (S0's HealthModifier 70.25 on 484), heroic the spec's (WP-H's).
        inline constexpr NH<std::uint32_t> kBossHealth = WailingCavernsRework::Health::kVerdan;

        // The swing (ruling 51, s7 #29 A): 3 s (from 3.5); about 12% / 25% of the tank row a swing (a guess), the
        // mean before armor, +-15%. The script sets both (the attack time and the weapon range) on both difficulties.
        std::uint32_t constexpr kSwingMs = 3000;
        inline constexpr NH<float> kSwingTankPct{ 12.f, 25.f };
        float constexpr kSwingSpread = 0.15f;
        float constexpr kRunSpeedPct = 60.f;                    // Lumbering: 60% of a player's run

        // Slam: every second attack; arms up 2 s, facing locked on the tank; a 90 degree cone, 10 yd + 1 a stack.
        std::uint32_t constexpr kSlamWindupMs = 2000;
        float constexpr kSlamArcDeg = 90.f;
        float constexpr kSlamBaseYd = 10.f;
        // Earthshaker: every third Slam; fists up 3.5 s; around him, 8 yd + 1 a stack.
        // R-C5 A (user 2026-12-10, CLEAR3): 2.5 s to 3.5 s; a melee tank 4-5 yd off his center outran 8 + stacks
        // yd only to about 11-12 stacks (tanks died at 11 and 15, tr-20261210-092113-3 and tr-20261210-085703-2);
        // 3.5 s reaches about 18-19.
        std::uint32_t constexpr kEarthshakerWindupMs = 3500;
        std::uint32_t constexpr kEarthshakerEverySlams = 3;
        float constexpr kEarthshakerBaseYd = 8.f;
        float constexpr kReachPerStackYd = 1.f;
        // The next swing comes this long after a Slam or Earthshaker lands: a swing, then a slam, about every 8 s.
        std::uint32_t constexpr kAfterSlamSwingMs = kSwingMs;
        // Normal 40%; heroic 60% plus 10% a stack (both Weakened).
        inline constexpr NH<float> kSlamPct{ 40.f, 60.f };
        float constexpr kSlamPerStackPctHeroic = 10.f;
        // The shake: 4% to everyone, plus 25% of that a stack (normal and heroic).
        float constexpr kShakeBasePct = 4.f;
        float constexpr kShakePerStack = 0.25f;

        // Grasping Vines: at 6 s, then every 12 s; 2 / 3 players (the tank included); 4 yd; 2 s; 20% / 50%, Weakened,
        // the 2 s root (Magic), a stack for each player caught. Heroic: every circle leaves a Living Vine.
        std::uint32_t constexpr kVinesFirstMs = 6000;
        std::uint32_t constexpr kVinesEveryMs = 12000;
        std::uint32_t constexpr kVinesWarnMs = 2000;
        inline constexpr NH<std::uint32_t> kVinesTargets{ 2, 3 };
        float constexpr kVinesRadiusYd = 4.f;
        inline constexpr NH<float> kVinesPct{ 20.f, 50.f };
        std::uint32_t constexpr kVinesRootMs = 2000;
        // Heroic (designer question 1, an unruled switch): the players about to be named are marked this long before
        // their circles, each with a Spot inside his reach in front of him (the bots' "Bait with an eligibility set",
        // S:1539). 0 turns it off: the circles land wherever the named stand.
        std::uint32_t constexpr kVineMarkLeadMs = 3000;
        // R-1-S m4: the marks (and their Spots in his front) never open while a Slam or an Earthshaker winds up or is
        // due to start inside the lead: they wait for the blow to land (about 6 s clear follow), at most this long,
        // then mark anyway (logged). The vines' 12 s cadence keeps its plan (the wait, its lead and the circles fit in
        // one period). R-C5 A: the longest wait is a full lead plus an Earthshaker wind-up (was 6000 at 2.5 s).
        std::uint32_t constexpr kVineMarkDeferMaxMs = kVineMarkLeadMs + kEarthshakerWindupMs;

        // Overgrowth. Normal: a stack every 20 s and one a catch, cap 8. Heroic: no cap; a vine gives one as it takes
        // root and one every 10 s it lives, a catch one; nothing from time alone.
        std::uint32_t constexpr kOvergrowthCapNormal = 8;
        std::uint32_t constexpr kTimeStackMs = 20000;           // normal only
        std::uint32_t constexpr kFeedEveryMs = 10000;           // heroic: a live vine
        inline constexpr NH<std::uint32_t> kDragStacks{ 1, 2 };
        // Rule 48: heroic has no design cap; these hold the count, the reach and the look (each logged once a pull).
        std::uint32_t constexpr kOvergrowthCeiling = 200;       // the client's counter caps at 255 (rule 25)
        float constexpr kReachCeilingYd = 38.f;                 // s7 #23 A: while Serpentis lives (68.6 yd away)
        std::uint32_t constexpr kLiveVinesCeiling = 40;
        // His size: x(1 + 5% a stack) of his own scale (VR: SetObjectScale per stack), at most x2.5 (VR flag 21).
        float constexpr kScalePerStack = 0.05f;
        float constexpr kScaleCeiling = 2.5f;

        // Lumbering: his target out of his reach this long (his own wind-ups paused) is dragged to his feet.
        std::uint32_t constexpr kDragOutOfReachMs = 4000;
        float constexpr kDragSpeedXY = 25.f;
        float constexpr kDragMinSpeedZ = 5.f;
        std::uint32_t constexpr kDragBeamMs = 1500;

        // Heroic placement: a vine spot at 70% of the Slam's reach (5 yd at least, 2 yd short of its end), the three
        // spots 25 degrees apart round his facing; every spot 3 yd off his floor's edge (rule 80) and 6 yd off the
        // shaft mouth.
        float constexpr kVineSpotFrac = 0.7f;
        float constexpr kVineSpotMinYd = 5.f;
        float constexpr kVineSpotShortYd = 2.f;
        float constexpr kVineSpotSpreadDeg = 25.f;
        float constexpr kSpotEdgeYd = 3.f;
        float constexpr kShaftKeepYd = 6.f;
        float constexpr kSpotRadiusYd = 2.5f;
        // The fallback tank Spot (s7 #10 B form): this far from his center on the aim bearing.
        float constexpr kAimSpotYd = 6.f;
        float constexpr kAimStepDeg = 5.f;

        std::uint32_t constexpr kRetryMs = 1000;                // rule 15: a refused bar tries again in 1 s
        std::uint32_t constexpr kReassertMs = 1000;             // rule 25: the count and the scale each second
        std::uint32_t constexpr kPruneDespawnMs = 1500;         // a cut vine sinks, then goes

        // Rule 81: the teaching tier's ladder (20% at 1 s, 30% at 1.5 s, 40% at 2 s, 50% at 3 s).
        constexpr float LadderMaxPct(std::uint32_t warnMs)
        {
            return warnMs >= 3000 ? 50.f : warnMs >= 2000 ? 40.f : warnMs >= 1500 ? 30.f : warnMs >= 1000 ? 20.f : 0.f;
        }

        static_assert(kSlamWindupMs >= WailingCavernsRework::kWarningFloorMs, "Slam warning under the 1.5 s floor");
        static_assert(kEarthshakerWindupMs >= WailingCavernsRework::kWarningFloorMs,
            "Earthshaker warning under the 1.5 s floor");
        static_assert(kVinesWarnMs >= WailingCavernsRework::kWarningFloorMs, "Vines warning under the 1.5 s floor");
        static_assert(kSlamPct.normal <= LadderMaxPct(kSlamWindupMs), "normal Slam over the teaching ladder");
        static_assert(kSlamPct.normal <= LadderMaxPct(kEarthshakerWindupMs), "normal Earthshaker over the ladder");
        static_assert(kVinesPct.normal <= LadderMaxPct(kVinesWarnMs), "normal Vines over the teaching ladder");
        static_assert(kVinesRootMs <= 2000, "the root is 2 s (S:1458)");
        static_assert(kSwingMs + kSlamWindupMs + kAfterSlamSwingMs == 8000, "a swing, then a slam, every 8 s");
        static_assert(kVineMarkLeadMs < kVinesFirstMs, "the first mark comes after the pull");
        static_assert(kVineMarkDeferMaxMs + kVineMarkLeadMs + kVinesWarnMs < kVinesEveryMs,
            "a held mark never shifts the vines' cadence");
        static_assert(kVineMarkLeadMs + kVinesWarnMs <= kAfterSlamSwingMs + kSwingMs,
            "a mark opened at a blow's landing ends, circles included, before the next wind-up");
        // R-1-S m5: the drag's landing tries bearings this far apart round the line to the dragged player.
        float constexpr kDragBearingStepDeg = 30.f;
    }

    // A beat's next due time: never starved (rule 11, RB-17).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint32_t periodMs, std::uint64_t nowMs)
    {
        std::uint64_t const next = dueMs + periodMs;
        std::uint64_t const floor = nowMs + periodMs / 2;
        return next > floor ? next : floor;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The attack cadence: swing, Slam, swing, Slam, swing, Earthshaker, ...
    // ----------------------------------------------------------------------------------------------------------------

    enum class Blow : std::uint8_t
    {
        Swing,
        Slam,
        Earthshaker,
    };

    // The blow of attack `attack` (1-based) of a pull: every second attack is a Slam, every third Slam an Earthshaker.
    constexpr Blow BlowOf(std::uint32_t attack)
    {
        if (attack == 0 || attack % 2 == 1)
            return Blow::Swing;
        std::uint32_t const slam = attack / 2;
        return slam % Tune::kEarthshakerEverySlams == 0 ? Blow::Earthshaker : Blow::Slam;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Overgrowth
    // ----------------------------------------------------------------------------------------------------------------

    struct Reach
    {
        float yd = 0.f;
        bool ceilingHit = false;    // s7 #23 A: held at 38 yd while Serpentis lives (logged)
    };

    constexpr Reach ReachOf(float baseYd, std::uint32_t stacks, bool serpentisAlive)
    {
        float const want = baseYd + Tune::kReachPerStackYd * float(stacks);
        if (serpentisAlive && want > Tune::kReachCeilingYd)
            return { Tune::kReachCeilingYd, true };
        return { want, false };
    }

    constexpr Reach SlamReach(std::uint32_t stacks, bool serpentisAlive)
    {
        return ReachOf(Tune::kSlamBaseYd, stacks, serpentisAlive);
    }

    constexpr Reach EarthshakerReach(std::uint32_t stacks, bool serpentisAlive)
    {
        return ReachOf(Tune::kEarthshakerBaseYd, stacks, serpentisAlive);
    }

    // Slam and Earthshaker: normal 40% flat (the ladder holds the avoidable hits), heroic 60% + 10% a stack.
    constexpr float SlamPct(bool heroic, std::uint32_t stacks)
    {
        return heroic ? Tune::kSlamPct.heroic + Tune::kSlamPerStackPctHeroic * float(stacks) : Tune::kSlamPct.normal;
    }

    // The shake: 4%, plus 25% of that a stack.
    constexpr float ShakePct(std::uint32_t stacks)
    {
        return Tune::kShakeBasePct * (1.f + Tune::kShakePerStack * float(stacks));
    }

    struct Count
    {
        std::uint32_t stacks = 0;
        bool ceilingHit = false;    // heroic only: the technical ceiling (logged)
    };

    // `current` plus `delta` (negative strips), never below 0; normal at most 8, heroic at most the ceiling.
    constexpr Count AddOvergrowth(std::uint32_t current, std::int32_t delta, bool heroic)
    {
        std::int64_t v = std::int64_t(current) + delta;
        if (v < 0)
            v = 0;
        std::uint32_t const top = heroic ? Tune::kOvergrowthCeiling : Tune::kOvergrowthCapNormal;
        if (v > std::int64_t(top))
            return { top, heroic };
        return { std::uint32_t(v), false };
    }

    struct Scale
    {
        float factor = 1.f;
        bool ceilingHit = false;
    };

    // His size over his own scale at `stacks`.
    constexpr Scale ScaleFor(std::uint32_t stacks)
    {
        float const want = 1.f + Tune::kScalePerStack * float(stacks);
        if (want > Tune::kScaleCeiling)
            return { Tune::kScaleCeiling, true };
        return { want, false };
    }

    // Normal: the time stacks owed `fightMs` into the pull (one each 20 s).
    constexpr std::uint32_t TimeStacksDue(std::uint64_t fightMs)
    {
        return std::uint32_t(fightMs / Tune::kTimeStackMs);
    }

    // Heroic: the feeding ticks owed a vine `ageMs` old (one each 10 s it lives; the root's stack is separate).
    constexpr std::uint32_t FeedTicksDue(std::uint64_t ageMs)
    {
        return std::uint32_t(ageMs / Tune::kFeedEveryMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Prune (heroic): every Living Vine under a landing Slam or Earthshaker is cut; each strips a stack and a blow that
    // cuts any strips one more (ruling 53).
    // ----------------------------------------------------------------------------------------------------------------

    inline bool InSlam(Vec2 apex, float facing, float reachYd, Vec2 p)
    {
        return DungeonKit::InFrontalCone(apex, facing, p, Tune::kSlamArcDeg, reachYd);
    }

    inline bool InEarthshaker(Vec2 apex, float reachYd, Vec2 p)
    {
        return DungeonKit::Distance(apex, p) <= reachYd;
    }

    constexpr std::uint32_t PruneStrip(std::uint32_t cut)
    {
        return cut == 0 ? 0 : cut + 1;
    }

    // How many of `vines` a blow cuts (a Slam: the cone at `facing`; an Earthshaker: the circle).
    inline std::uint32_t CountCut(std::span<Vec2 const> vines, Vec2 apex, float facing, float reachYd, bool earthshaker)
    {
        std::uint32_t n = 0;
        for (Vec2 const& v : vines)
            if (earthshaker ? InEarthshaker(apex, reachYd, v) : InSlam(apex, facing, reachYd, v))
                ++n;
        return n;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His floor (WailingCavernsRework::VerdanArena: his half of the island cavern, z -33.4..-17.4)
    // ----------------------------------------------------------------------------------------------------------------

    inline std::vector<Vec2> const& Room()
    {
        static std::vector<Vec2> const room = WailingCavernsRework::VerdanArena().regions.front().polygon;
        return room;
    }

    inline bool InRoom(Vec2 p)
    {
        return DungeonKit::PointInPolygon(std::span<Vec2 const>(Room()), p);
    }

    inline float DistanceToRoomEdge(Vec2 p)
    {
        std::vector<Vec2> const& room = Room();
        float best = 1e9f;
        for (std::size_t i = 0, j = room.size() - 1; i < room.size(); j = i++)
            best = std::min(best, DungeonKit::SegmentDistance(room[j], room[i], p));
        return best;
    }

    // The east rim (NAVMESH "Edges": his 4 open-drop samples of 71, drops of 3 to 15 yd, 28 to 31 yd from him; the
    // shaft's mouth just east of it). The hull's edge runs 1 to 4 yd outside it there, so the rim is kept apart.
    inline std::array<Vec2, 4> constexpr kEastRim{ { { -52.f, 40.f }, { -54.f, 44.f }, { -55.f, 48.f },
        { -55.f, 52.f } } };

    inline float DistanceToRim(Vec2 p)
    {
        float best = 1e9f;
        for (std::size_t i = 1; i < kEastRim.size(); ++i)
            best = std::min(best, DungeonKit::SegmentDistance(kEastRim[i - 1], kEastRim[i], p));
        return best;
    }

    // Floor a player may be landed on: inside his half, 3 yd off its edge and off the east rim (rule 80).
    inline bool LandingOk(Vec2 p)
    {
        return InRoom(p) && DistanceToRoomEdge(p) >= Tune::kSpotEdgeYd && DistanceToRim(p) >= Tune::kSpotEdgeYd;
    }

    // A spot a player may be sent to: a landing spot also 6 yd off the shaft mouth (the way down).
    inline bool SpotOk(Vec2 p)
    {
        Vec2 const shaft{ WailingCavernsRework::kShaftMouth.x, WailingCavernsRework::kShaftMouth.y };
        return LandingOk(p) && DungeonKit::Distance(p, shaft) >= Tune::kShaftKeepYd;
    }

    // Heroic: up to `count` vine spots in front of him (at `facing`) inside his Slam's reach: 70% of the reach (5 yd
    // at least, 2 yd short of the end), spread 25 degrees apart round the facing (0, +25, -25, +50, ...). A spot off
    // his floor steps in 1 yd at a time to 5 yd, then tries the next bearing; none is nullopt for that player.
    inline std::vector<std::optional<Vec2>> VineSpots(Vec2 apex, float facing, float slamReachYd, std::uint32_t count)
    {
        float const top = std::max(Tune::kVineSpotMinYd, slamReachYd - Tune::kVineSpotShortYd);
        float const want = std::clamp(Tune::kVineSpotFrac * slamReachYd, Tune::kVineSpotMinYd, top);
        float const step = Tune::kVineSpotSpreadDeg * DungeonKit::kPi / 180.f;
        float const half = Tune::kSlamArcDeg * 0.5f * DungeonKit::kPi / 180.f;
        std::vector<std::optional<Vec2>> out;
        std::vector<int> used;
        for (std::uint32_t n = 0; n < count; ++n)
        {
            std::optional<Vec2> found;
            for (int k = 0; k < 8 && !found; ++k)
            {
                int const slot = (k % 2 == 1) ? (k + 1) / 2 : -(k / 2);
                if (std::find(used.begin(), used.end(), slot) != used.end())
                    continue;
                float const off = float(slot) * step;
                if (std::fabs(off) > half + 1e-4f)
                    continue;
                for (float d = want; d >= Tune::kVineSpotMinYd - 1e-3f && !found; d -= 1.f)
                {
                    Vec2 const p = DungeonKit::Advance(apex, facing + off, d);
                    if (SpotOk(p))
                    {
                        found = p;
                        used.push_back(slot);
                    }
                }
            }
            out.push_back(found);
        }
        return out;
    }

    // The fallback aim (s7 #10, the scripted tank Spot): the bearing from him whose Slam cone (at `reachYd`) holds the
    // most vines, stepping 5 degrees; ties go to the bearing nearest `current`. `best` gets the count (0: no vine in
    // reach on any bearing: keep `current`).
    inline float AimBearing(std::span<Vec2 const> vines, Vec2 apex, float reachYd, float current, std::uint32_t* best)
    {
        std::uint32_t top = 0;
        float bearing = current;
        float nearest = 1e9f;
        int const steps = int(std::lround(360.f / Tune::kAimStepDeg));
        for (int i = 0; i < steps; ++i)
        {
            float const b = float(i) * Tune::kAimStepDeg * DungeonKit::kPi / 180.f;
            std::uint32_t const n = CountCut(vines, apex, b, reachYd, false);
            float diff = std::fabs(b - current);
            while (diff > DungeonKit::kPi)
                diff = std::fabs(diff - DungeonKit::kTwoPi);
            if (n > top || (n == top && n > 0 && diff < nearest))
            {
                top = n;
                bearing = b;
                nearest = diff;
            }
        }
        if (best)
            *best = top;
        return top ? bearing : current;
    }

    // The tank's Spot for an aim bearing: kAimSpotYd from him on it, stepping in to 3 yd when off his floor.
    inline std::optional<Vec2> AimSpot(Vec2 apex, float bearing)
    {
        for (float d = Tune::kAimSpotYd; d >= 3.f - 1e-3f; d -= 1.f)
        {
            Vec2 const p = DungeonKit::Advance(apex, bearing, d);
            if (SpotOk(p))
                return p;
        }
        return std::nullopt;
    }

    // The drag's landing (rule 80, R-1-S m5): `standYd` from him toward the dragged player, stepping in to 1 yd; then
    // the same on bearings 30 degrees either side of it, out to behind him. Every candidate is a SpotOk one (his
    // floor, 3 yd off its edge and the east rim, 6 yd off the shaft mouth). None: nullopt (the caller skips the pull).
    inline std::optional<Vec2> DragLanding(Vec2 apex, Vec2 player, float standYd)
    {
        float const toward = DungeonKit::BearingTo(apex, player);
        float const step = Tune::kDragBearingStepDeg * DungeonKit::kPi / 180.f;
        int const sides = int(std::lround(180.f / Tune::kDragBearingStepDeg));
        for (int k = 0; k <= 2 * sides; ++k)
        {
            int const slot = (k % 2 == 1) ? (k + 1) / 2 : -(k / 2);
            float const bearing = toward + float(slot) * step;
            for (float d = std::max(1.f, standYd); d >= 1.f - 1e-3f; d -= 1.f)
            {
                Vec2 const p = DungeonKit::Advance(apex, bearing, d);
                if (SpotOk(p))
                    return p;
            }
        }
        return std::nullopt;
    }

    // R-1-S m4: ms until the next Slam or Earthshaker starts its wind-up. A wind-up under way or a refused blow
    // waiting for its retry is now (0); else the swing timer, plus one swing when the next attack is a plain swing
    // (the cadence alternates). A target out of his reach only delays it, so the estimate errs early, never late.
    constexpr std::uint32_t MsToNextBlow(std::uint32_t attacks, std::uint32_t attackTimerMs, bool windingUp,
        bool retryPending)
    {
        if (windingUp || retryPending)
            return 0;
        return BlowOf(attacks + 1) == Blow::Swing ? attackTimerMs + Tune::kSwingMs : attackTimerMs;
    }

    // The marks may open now: their whole lead fits before the next wind-up, or they have waited the longest allowed.
    constexpr bool VineMarkMayOpen(std::uint32_t msToNextBlow, std::uint32_t heldMs)
    {
        return msToNextBlow >= Tune::kVineMarkLeadMs || heldMs >= Tune::kVineMarkDeferMaxMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lumbering: the out-of-reach clock
    // ----------------------------------------------------------------------------------------------------------------

    class LumberClock
    {
    public:
        // `outOfReach`: his target is out of his melee reach now; `paused`: his own wind-up (he stands on purpose).
        // True once the target has been out for 4 s (the clock restarts).
        bool Update(std::uint32_t diffMs, bool outOfReach, bool paused)
        {
            if (!outOfReach)
            {
                _outMs = 0;
                return false;
            }
            if (paused)
                return false;
            _outMs += diffMs;
            if (_outMs < Tune::kDragOutOfReachMs)
                return false;
            _outMs = 0;
            return true;
        }

        void Reset() { _outMs = 0; }
        std::uint32_t OutMs() const { return _outMs; }

    private:
        std::uint32_t _outMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18: the heroic prune rate (section 3.6: one stack per 12 s at best) and the normal growth
    // ----------------------------------------------------------------------------------------------------------------

    // Heroic, one vine cycle (12 s) with every vine cut before it feeds and no catch: +n at root, -(n + 1) at the cut.
    constexpr std::int32_t BestCaseNetPerCycle(std::uint32_t vines)
    {
        return std::int32_t(vines) - std::int32_t(PruneStrip(vines));
    }
}

#endif
