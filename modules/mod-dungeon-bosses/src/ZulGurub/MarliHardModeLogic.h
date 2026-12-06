/*
 * mod-dungeon-bosses, Zul'Gurub D3H: High Priestess Mar'li's hard mode, Two bodies and Into the nest (heroic only;
 * rulings 63, 70, 72, 73, 78-80). The pure, host-testable part (no engine headers; tests/zg_marli_hard_mode_test.cpp).
 * WP-D3H owns this file: the ids of its slice and of the top of Mar'li's creature range, its texts and tags, the tuning
 * (`namespace Tune`, rule 12) and the rules marli_hard_mode.cpp runs: the phase, Kinship, Mend's and the nest shocks'
 * beats, the nest's geometry (body spots, the ring and the loose eggs, the haul's landing spots) and the eggs' hatch.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "High Priestess Mar'li", "Hard mode" and Build spec ML15-ML20; HANDOFF
 * section 3.7.3 (hard mode part), section 3.5 rule 32, section 7 #20 A (the nest is a fixed point at the best disc
 * (-12304.8, -1662.8), 9 yd of floor past the 20 yd ring, where both bodies walk at 40%), Df-31 (the nest eggs are
 * creatures with small zones). D3's hooks: MarliFight.h.
 *
 *   ML15 Two bodies     the offering splits her at the pull: the Avatar of Shadra (301427) walks out of her; one
 *                       health bar (SharedHealthPool, 335,000 a player); the Avatar carries the spider kit
 *                       (Corrosive, Poison Shock, Web Spray from the pull; the wraps stay on D3's 50 s grid), the
 *                       priestess the troll kit the whole fight
 *   ML13 (HM)           the Avatar, not the priestess, leaves its tank 8 s after a wrap to feed on a cocoon (until 40%)
 *   ML16 Kinship        within 20 yd of each other both deal +50% (their melee: rule 2)
 *   ML17 Mend           the priestess's 3 s cast (kick) heals the bar 3%, at cycle offsets 5 s and 27 s
 *   ML18 Into the nest  at 40%: both bodies walk to the nest and root 22 yd apart; the Avatar hauls the raid in (one
 *                       hop); a ring of eggs at 20 yd (one per 4 yd) and 1 loose egg per 2 players inside; an egg
 *                       hatches a Spawn on a Poison Shock within 5 yd or a player within 3 yd for 3 s. Web Spray, To
 *                       the nest, the mother feeds and Webbers stop (ruling 78); Bursters and Leapers still come 25 s
 *                       after each wrap, from outside the ring
 *   ML19 Nest shocks    the Volley's beats (cycle 10 s and 30 s) become Poison Shock on 1 per 5, on top of the
 *                       Avatar's own every 8 s
 *   ML20                the hard enrage at 8:00 (ruling 80) also hatches every nest egg left
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_MARLI_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_MARLI_HARD_MODE_LOGIC_H

#include "DungeonKitRaidCount.h"
#include "MarliLogic.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ZgMarliHardMode
{
    using ZulGurubRework::IdRange;
    using ZgMarli::Point2;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_MARLI;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "marlihm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its creatures at the top of Mar'li's range.
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsMarliHardMode;
    inline constexpr IdRange kCreatureRange = ZgMarli::kHardModeCreatures;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (apps/dbc-tools source/npcs/zul_gurub/marli_hard_mode.py declares the same ids; lib/test_zul_gurub_marli_
    // hard_mode.py pins them). D3's rows are used as they are: Corrosive Poison 215605, Poison Shock 215606 (the nest
    // shocks), the mother's Feed 215622 and its heal 215623 (the Avatar's), Hatch 215614, The Brood Wakes 215613.
    // ----------------------------------------------------------------------------------------------------------------
    enum Spells : std::uint32_t
    {
        SPELL_KINSHIP           = kSpellSlice.first + 0,    // ML16 +50% damage done while the bodies stand close
        SPELL_MEND              = kSpellSlice.first + 1,    // ML17 3 s cast (kick): the bar +3% (spell_zg_marli_mend)
        SPELL_INTO_THE_NEST     = kSpellSlice.first + 2,    // ML18 the haul's web on each player (look)
        SPELL_NESTING           = kSpellSlice.first + 3,    // ML18 on both bodies while rooted in the nest (marker)
    };
    std::uint32_t constexpr kSpellCount = 4;

    enum Creatures : std::uint32_t
    {
        NPC_AVATAR_OF_SHADRA    = 301427,   // ML15 the second body (Dryder CDI 15226, x3 in all)
        NPC_NEST_EGG            = 301428,   // ML18 an egg of the nest: an invisible stalker under a stock egg object
    };

    // creature_text: Mar'li's groups 10 and 11 (D3 reserved 10-12; 12 stays spare); the Avatar's own group 0.
    enum Texts : std::uint8_t
    {
        EMOTE_TWO_BODIES        = ZgMarli::kFirstHardModeText,      // 10 "%s tears in two. ..."
        SAY_INTO_THE_NEST       = ZgMarli::kFirstHardModeText + 1,  // 11 "Come. See where my children sleep."
    };
    std::uint8_t constexpr AVATAR_EMOTE_FEEDS = 0;      // 301427: "%s turns to feed on $n!"

    // Registry tags: the Mar'li block of mod-boss-mechanics ZulGurubDrillTags.h (tag = 249 + the ML number; the park
    // is a shared-file request, the others are named there already).
    enum Tags : std::uint32_t
    {
        TAG_KINSHIP_PARK        = 265,                      // ML16 the Avatar's tank spot (bots only)
        TAG_EGG_RING            = ZgMarli::TAG_EGG_RING,    // ML18 the nest's eggs (one ZoneSet), 267
        // ML19 the nest's Poison Shock Spreads: D3's ML6 tag (BM's kZgTagPoisonShock "and ML19 in the nest", G1)
        TAG_NEST_SHOCK          = ZgMarli::TAG_POISON_SHOCK,
    };

    float constexpr kPi = 3.14159265f;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 12). Percents are of the reference row (60h); spell values live in marli_hard_mode.py.
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // ML15: one bar, 6.70M at 20 (SPEC Build spec; HANDOFF section 3.6). Hard mode at least heroic.
        std::uint32_t constexpr kHealthPerPlayer = 335000;
        static_assert(kHealthPerPlayer >= ZgMarli::Tune::kHeroicHealthPerPlayer, "hard mode below heroic health");
        // ML20 (ruling 80): 8:00 on the hard mode (normal and heroic keep 6:30): a longer fight on a larger bar.
        std::uint32_t constexpr kHardEnrageMs = 480000;
        static_assert(kHardEnrageMs >= ZgMarli::Tune::kHardEnrageMs, "the hard mode enrage comes before heroic's");

        // ML15 the Avatar.
        float constexpr kAvatarSpawnYd = 3.f;               // it walks out of her
        // Bots: the Avatar's tank holds it on a spot 30 yd from her spawn toward the egg field (Kinship off).
        float constexpr kAvatarParkFromSpawnYd = 30.f;
        float constexpr kAvatarParkRadiusYd = 6.f;
        std::uint32_t constexpr kParkMs = 20000;
        std::uint32_t constexpr kParkRenewMs = 15000;
        // "The tanks trade bosses when the Corrosive Poison stacks get high": the bots' swap on the Avatar.
        std::uint8_t constexpr kSwapAtStacks = 3;

        // ML13 on the hard mode: the Avatar feeds (D3's numbers: 8 s after a wrap, 3 stacks, 20% a second to the
        // player, 1% of the bar a second, within 6 yd, 60 s at most).
        std::uint32_t constexpr kFeedAfterWrapMs = ZgMarli::Tune::kMotherAfterWrapMs;

        // ML16 Kinship (ruling 72).
        float constexpr kKinshipYd = 20.f;
        std::uint32_t constexpr kKinshipDamagePct = 50;

        // ML17 Mend: a 3 s cast, 3% of the bar ("Proposal: every 30 sec": two a 50 s cycle, 22 and 28 s apart, in
        // the troll kit's free windows, the file header of MarliLogic.h).
        std::uint32_t constexpr kMendCastMs = 3000;
        std::uint32_t constexpr kMendBasisPoints = 300;
        inline constexpr std::uint32_t kMendOffsetsMs[] = { 5000, 27000 };
        // A Mend whose beat finds her casting waits this long for the cast to end (a troll cast a tick late), then
        // skips (logged).
        std::uint32_t constexpr kMendWaitMs = 1500;

        // ML18 the nest (section 7 #20 A; NAVMESH 3: the best disc, r 29.2 of floor).
        float constexpr kNestX = -12304.8f;
        float constexpr kNestY = -1662.8f;
        float constexpr kNestZ = 131.3f;
        float constexpr kNestAtPct = 40.f;                  // ruling 78
        // The bodies root this far either side of the nest, across the way in: 22 yd apart, so Kinship stays the
        // tanks' to avoid (a designer question: rooted at one point they would carry +50% to the end).
        float constexpr kNestBodyOffsetYd = 11.f;
        static_assert(2.f * kNestBodyOffsetYd > kKinshipYd, "the rooted bodies would share Kinship");
        std::uint32_t constexpr kNestWalkMaxMs = 15000;     // a body not there by then is put there
        float constexpr kNestArriveYd = 2.f;
        float constexpr kFloorToleranceYd = 5.f;            // a spot's map height within this of the nest's
        // The ring (rulings 79, 80): eggs every 4 yd at 20 yd from the nest (31), 1 loose egg per 2 players inside.
        float constexpr kRingRadiusYd = 20.f;
        float constexpr kEggSpacingYd = 4.f;
        std::uint32_t constexpr kLooseEggPerK = 2;
        float constexpr kLooseEggMinYd = 3.f;               // from the nest
        float constexpr kLooseEggMaxYd = 15.f;
        float constexpr kLooseEggSpacingYd = 4.f;
        float constexpr kLooseEggBodyClearYd = 5.f;         // off a body's spot (its tank stands there)
        float constexpr kGridStepYd = 1.5f;
        // The hatch (ruling 73): a player within 3 yd for 3 s, or a Poison Shock landing within 5 yd.
        float constexpr kEggTouchYd = 3.f;
        std::uint32_t constexpr kEggTouchMs = 3000;
        float constexpr kShockHatchYd = 5.f;
        std::uint32_t constexpr kEggTickMs = 250;
        std::uint32_t constexpr kEggRingWarnMs = 1000;
        std::uint32_t constexpr kEggObjectLifeSec = 600;    // the egg object outlives any fight (its stalker ends it)
        // The haul (one hop): landing spots within 16 yd of the nest, 3.5 yd off every egg, 2.5 yd apart; a tank lands
        // 4 yd from its body toward the nest.
        float constexpr kHaulSpeedXY = 30.f;
        // Ruling 15: loss of control 2 s at most; a far player (80-90 yd from the nest) hops faster to land in time.
        std::uint32_t constexpr kHaulMaxAirMs = 2000;
        float constexpr kHaulMinSpeedZ = 10.f;
        float constexpr kLandMaxYd = 16.f;
        float constexpr kLandEggClearYd = 3.5f;
        float constexpr kLandBodyClearYd = 3.f;
        float constexpr kLandSpacingYd = 2.5f;
        float constexpr kTankLandYd = 4.f;
        // The mixed wave hatches this far from the nest toward the egg field, 6 yd outside the ring.
        float constexpr kWaveOutsideYd = 26.f;
        static_assert(kWaveOutsideYd > kRingRadiusYd, "the wave must come from outside the ring");

        // ML19: 1 per 5 at the Volley's beats, on top of the Avatar's own every 8 s (D3's grid); a priestess beat
        // within 2 s of the Avatar's slips to 2 s after it (rule 23).
        std::uint32_t constexpr kNestShockPerK = 5;
        std::uint32_t constexpr kAvatarShockFirstMs = ZgMarli::Tune::kShockFirstMs;
        std::uint32_t constexpr kAvatarShockEveryMs = ZgMarli::Tune::kShockEveryMs;
        std::uint32_t constexpr kShockSlipMs = 2000;
        float constexpr kShockRoomYd = 18.f;                // a carrier bot's spot stays inside the ring
    }

    // S0's frame name.
    std::uint32_t constexpr kHealthPerPlayer = Tune::kHealthPerPlayer;

    // ----------------------------------------------------------------------------------------------------------------
    // The phase
    // ----------------------------------------------------------------------------------------------------------------

    enum class Phase : std::uint8_t
    {
        TwoBodies,      // from the pull
        Walking,        // 40%: both bodies on their way to the nest
        Nest,           // rooted, the raid hauled in, the eggs out
    };

    constexpr char const* PhaseName(Phase phase)
    {
        switch (phase)
        {
            case Phase::TwoBodies:
                return "two-bodies";
            case Phase::Walking:
                return "walking";
            case Phase::Nest:
                return "nest";
        }
        return "?";
    }

    constexpr bool NestDue(float barPct)
    {
        return barPct <= Tune::kNestAtPct;
    }

    constexpr bool KinshipOn(float distYd)
    {
        return distYd <= Tune::kKinshipYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Counts (the frame's held count, rule 11)
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t LooseEggCount(std::uint32_t held)
    {
        return DungeonKit::RaidCount::Targets(held, Tune::kLooseEggPerK);
    }

    constexpr std::uint32_t NestShockCount(std::uint32_t held)
    {
        return DungeonKit::RaidCount::Targets(held, Tune::kNestShockPerK);
    }

    // The eggs of a ring of radius `r`, one per `spacing` of its length, round half up.
    inline std::uint32_t RingEggCount(float r, float spacing)
    {
        if (r <= 0.f || spacing <= 0.f)
            return 0;
        return static_cast<std::uint32_t>(std::lround(2.f * kPi * r / spacing));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Beats (rule 30's table: tests/zg_marli_hard_mode_test.cpp)
    // ----------------------------------------------------------------------------------------------------------------

    // The first fight time strictly after `afterMs` at one of `offsets` (sorted) of the 50 s cycle.
    template <std::size_t N>
    constexpr std::uint32_t NextOnCycle(std::uint32_t afterMs, std::uint32_t const (&offsets)[N])
    {
        std::uint32_t const every = ZgMarli::Tune::kWrapEveryMs;
        std::uint32_t const cycle = afterMs / every;
        for (std::uint32_t c = cycle; c <= cycle + 1; ++c)
            for (std::uint32_t off : offsets)
                if (c * every + off > afterMs)
                    return c * every + off;
        return (cycle + 2) * every + offsets[0];
    }

    constexpr std::uint32_t NextMendAt(std::uint32_t afterMs)
    {
        return NextOnCycle(afterMs, Tune::kMendOffsetsMs);
    }

    // ML19: the priestess's nest shocks sit on the Volley's beats (MarliLogic.h kVolleyOffsetsMs).
    constexpr std::uint32_t NextPriestessShockAt(std::uint32_t afterMs)
    {
        return NextOnCycle(afterMs, ZgMarli::Tune::kVolleyOffsetsMs);
    }

    // The Avatar's shocks: D3's grid (6 s, then every 8 s from the pull), the first one strictly after `afterMs`.
    constexpr std::uint32_t NextAvatarShockAt(std::uint32_t afterMs)
    {
        std::uint32_t const first = Tune::kAvatarShockFirstMs;
        std::uint32_t const every = Tune::kAvatarShockEveryMs;
        if (afterMs < first)
            return first;
        return first + ((afterMs - first) / every + 1) * every;
    }

    // Rule 23: `at` moves to `gap` after `other` when the two would land within `gap` of each other.
    constexpr std::uint32_t SlipOff(std::uint32_t at, std::uint32_t other, std::uint32_t gap)
    {
        bool const near = at >= other ? at - other < gap : other - at < gap;
        return near ? other + gap : at;
    }

    // ML19 in the nest: the priestess's next shocks strictly after `afterMs`, slipped off the Avatar's beat nearest to
    // them (30 s of every cycle is both: 6 + 3 x 8).
    constexpr std::uint32_t NextNestShockAt(std::uint32_t afterMs)
    {
        std::uint32_t const at = NextPriestessShockAt(afterMs);
        std::uint32_t const gap = Tune::kShockSlipMs;
        std::uint32_t const avatar = NextAvatarShockAt(at >= gap ? at - gap : 0);
        return SlipOff(at, avatar, gap);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Geometry
    // ----------------------------------------------------------------------------------------------------------------

    // The haul's horizontal speed for a hop of `distYd`: kHaulSpeedXY, faster when that would keep the player in the
    // air longer than ruling 15's 2 s (R-PRI-A m2: about 3.3 s from 90 yd at 30 yd/s).
    inline float HaulSpeed(float distYd)
    {
        return std::max(Tune::kHaulSpeedXY, distYd * 1000.f / float(Tune::kHaulMaxAirMs));
    }

    inline float Dist(Point2 a, Point2 b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    inline Point2 NestPoint()
    {
        return { Tune::kNestX, Tune::kNestY };
    }

    inline Point2 SpawnPoint()
    {
        return { ZulGurubRework::kMarliSpawn.x, ZulGurubRework::kMarliSpawn.y };
    }

    inline Point2 FieldPoint()
    {
        return { ZulGurubRework::kMarliEggField.x, ZulGurubRework::kMarliEggField.y };
    }

    // `dist` from `from` toward `to` (`from` when they meet).
    inline Point2 Toward(Point2 from, Point2 to, float dist)
    {
        float const d = Dist(from, to);
        if (d <= 0.f)
            return from;
        return { from.x + (to.x - from.x) * dist / d, from.y + (to.y - from.y) * dist / d };
    }

    struct BodySpots
    {
        Point2 priestess;
        Point2 avatar;
    };

    // ML18: the bodies root either side of the nest, across the way in from her spawn.
    inline BodySpots NestBodySpots()
    {
        Point2 const nest = NestPoint();
        Point2 const spawn = SpawnPoint();
        float const d = Dist(spawn, nest);
        // the unit vector across the way in (the way in turned a quarter)
        float const ux = d > 0.f ? -(nest.y - spawn.y) / d : 1.f;
        float const uy = d > 0.f ? (nest.x - spawn.x) / d : 0.f;
        float const o = Tune::kNestBodyOffsetYd;
        return { { nest.x - ux * o, nest.y - uy * o }, { nest.x + ux * o, nest.y + uy * o } };
    }

    // The Avatar's park before the nest (bots): kAvatarParkFromSpawnYd from her spawn toward the egg field.
    inline Point2 AvatarParkPoint()
    {
        return Toward(SpawnPoint(), FieldPoint(), Tune::kAvatarParkFromSpawnYd);
    }

    // The mixed wave's hatch point in the nest: outside the ring toward the egg field.
    inline Point2 NestWavePoint()
    {
        return Toward(NestPoint(), FieldPoint(), Tune::kWaveOutsideYd);
    }

    // `count` points evenly on a circle, the first at `startAngle`.
    inline std::vector<Point2> RingSpots(Point2 center, float r, std::uint32_t count, float startAngle)
    {
        std::vector<Point2> out;
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            float const a = startAngle + 2.f * kPi * float(i) / float(count);
            out.push_back({ center.x + r * std::cos(a), center.y + r * std::sin(a) });
        }
        return out;
    }

    // The points of a square grid of `step` whose distance from `center` lies in [minR, maxR] (row by row).
    inline std::vector<Point2> DiscGrid(Point2 center, float minR, float maxR, float step)
    {
        std::vector<Point2> out;
        if (step <= 0.f || maxR < minR)
            return out;
        int const n = static_cast<int>(std::floor(maxR / step));
        for (int iy = -n; iy <= n; ++iy)
            for (int ix = -n; ix <= n; ++ix)
            {
                Point2 const p{ center.x + float(ix) * step, center.y + float(iy) * step };
                float const d = Dist(center, p);
                if (d >= minR && d <= maxR)
                    out.push_back(p);
            }
        return out;
    }

    struct Keepout
    {
        Point2 at;
        float radius = 0.f;
    };

    inline bool InsideAny(Point2 p, std::vector<Keepout> const& keepouts)
    {
        for (Keepout const& k : keepouts)
            if (Dist(p, k.at) < k.radius)
                return true;
        return false;
    }

    // Up to `count` candidates in the order `order` (a shuffle of indices the caller made): none inside a keepout,
    // none closer than `minBetween` to one already picked. Returns candidate indices.
    inline std::vector<std::size_t> PickSpaced(std::vector<Point2> const& candidates,
        std::vector<std::size_t> const& order, std::size_t count, std::vector<Keepout> const& keepouts,
        float minBetween)
    {
        std::vector<std::size_t> out;
        for (std::size_t i : order)
        {
            if (out.size() >= count)
                break;
            if (i >= candidates.size() || InsideAny(candidates[i], keepouts))
                continue;
            bool clear = true;
            for (std::size_t j : out)
                if (Dist(candidates[i], candidates[j]) < minBetween)
                {
                    clear = false;
                    break;
                }
            if (clear)
                out.push_back(i);
        }
        return out;
    }

    // The live eggs within `r` of `at` (a Poison Shock's landing).
    inline std::vector<std::size_t> EggsWithin(std::vector<Point2> const& eggs, std::vector<bool> const& live,
        Point2 at, float r)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < eggs.size(); ++i)
            if (i < live.size() && live[i] && Dist(eggs[i], at) <= r)
                out.push_back(i);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The eggs' touch (ruling 73): a player within kEggTouchYd of a live egg for kEggTouchMs without leaving it hatches
    // it. Per egg and per player: stepping out starts that player's clock again.
    // ----------------------------------------------------------------------------------------------------------------

    struct Walker
    {
        std::uint64_t key = 0;
        Point2 at;
    };

    class EggWatch
    {
    public:
        void Reset(std::size_t eggs)
        {
            _dwell.assign(eggs, {});
        }

        // One step of `dtMs`: returns the eggs to hatch now (their clocks cleared).
        std::vector<std::size_t> Update(std::vector<Point2> const& eggs, std::vector<bool> const& live,
            std::vector<Walker> const& players, std::uint32_t dtMs)
        {
            std::vector<std::size_t> hatch;
            if (_dwell.size() < eggs.size())
                _dwell.resize(eggs.size());
            for (std::size_t e = 0; e < eggs.size(); ++e)
            {
                std::vector<std::pair<std::uint64_t, std::uint32_t>>& clocks = _dwell[e];
                if (e >= live.size() || !live[e])
                {
                    clocks.clear();
                    continue;
                }
                std::vector<std::pair<std::uint64_t, std::uint32_t>> next;
                bool due = false;
                for (Walker const& w : players)
                {
                    if (Dist(w.at, eggs[e]) > Tune::kEggTouchYd)
                        continue;
                    std::uint32_t ms = dtMs;
                    for (auto const& c : clocks)
                        if (c.first == w.key)
                        {
                            ms += c.second;
                            break;
                        }
                    next.emplace_back(w.key, ms);
                    if (ms >= Tune::kEggTouchMs)
                        due = true;
                }
                if (due)
                {
                    hatch.push_back(e);
                    next.clear();
                }
                clocks = std::move(next);
            }
            return hatch;
        }

        // The longest clock on egg `e` now (0: nobody near it).
        std::uint32_t Longest(std::size_t e) const
        {
            std::uint32_t best = 0;
            if (e < _dwell.size())
                for (auto const& c : _dwell[e])
                    best = std::max(best, c.second);
            return best;
        }

    private:
        std::vector<std::vector<std::pair<std::uint64_t, std::uint32_t>>> _dwell;
    };
}

#endif
