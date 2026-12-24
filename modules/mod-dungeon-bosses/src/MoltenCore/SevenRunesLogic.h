/*
 * mod-dungeon-bosses, Molten Core: the seven runes' pure rules and numbers (D10H, Ragnaros's hard mode;
 * docs/dungeons/molten-core-ragnaros-rework.md "Hard mode"; HANDOFF 3.7 and section 7 #19). No engine header:
 * tests/mcore_seven_runes_test.cpp includes it as it is. The data twin is apps/dbc-tools
 * source/npcs/molten_core/ragnaros_hard_mode.py (lib/test_mcore_ragnaros_hard_mode.py pins the ids and the shared
 * numbers). What turns a brand on him is the brand director's (BrandsLogic.h TurnTune).
 *
 *   PhaseGate      the blow that would kill him, the rise, then a bar he can die on
 *   LivingFlame    the phase's clock: a pulse every 10 s, each worse than the last
 *   KressHolds     when Kress may fire so that its pool lands while the hammer is in the floor
 *   posts          dry spots on the ledge round his pool, and which one a bot with a brand walks to
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_SEVEN_RUNES_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_SEVEN_RUNES_LOGIC_H

#include "BrandsLogic.h"
#include "DungeonKitMath.h"
#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace McSevenRunes
{
    using namespace MoltenCoreRework;
    using DungeonKit::Vec2;

    constexpr std::uint32_t kSlot = SLOT_RAGNAROS;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (HANDOFF 3.3: spells 225800-225879, creatures 302375-302384, gameobjects 301680-301684, tags 1770-1779)
    // ----------------------------------------------------------------------------------------------------------------

    enum Spell : std::uint32_t
    {
        SPELL_LIVING_FLAME_HIT      = 225800,   // a pulse (resolve copy)
        SPELL_LIVING_FLAME_STATE    = 225801,   // on him: a stack a pulse
        SPELL_BROKEN_RUNE           = 225802,   // on him: damage taken up, a stack a rune
        SPELL_RUNE_BURST            = 225803,   // a rune's flame goes out
    };
    constexpr std::uint32_t kSpellLast = 225803;

    constexpr std::uint32_t GO_RUNE_FLAME = 301680;

    enum Tag : std::uint32_t
    {
        TAG_LIVING_FLAME            = 1770,
        TAG_LEAD_BOMB               = 1771,     // where a bot takes Zeth's bomb
        TAG_LEAD_CHAIN              = 1772,     // ... an end of Theri's chain
        TAG_LEAD_POOL               = 1773,     // ... Kress's mark
        TAG_LEAD_PORTAL             = 1774,     // ... Mazj's mark
        TAG_LEAD_FIRESWORN          = 1775,     // ... Blaz's Firesworn, which walks after it
    };

    // creature_text 11502, after D10's.
    enum Text : std::uint8_t
    {
        SAY_RISE                    = 16,
        EMOTE_RUNES                 = 17,
        EMOTE_LIVING_FLAME          = 18,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers
    // ----------------------------------------------------------------------------------------------------------------

    namespace Tune
    {
        constexpr std::uint32_t kBarPerPlayer = 150000;
        constexpr float kRaidYd = 100.f;

        constexpr std::uint32_t kFlameEveryMs = 10000;
        constexpr std::uint32_t kFlameFirstPct = 15;
        constexpr std::uint32_t kFlameStepPct = 5;
        constexpr std::uint32_t kFlameCeilingPct = 200;     // no cap in the design; nobody lives through half of it
        constexpr std::uint32_t kFlameStackCap = 38;        // the pulse that reaches the ceiling

        // Kress keeps its turn until the hammer has been in the floor this long, and gives it up again when its 4 s
        // mark would outlast the hammer's 8 s.
        constexpr std::uint32_t kKressFromMs = 1000;
        constexpr std::uint32_t kKressToMs = 3500;

        // The seven flames stand on the lava, inside the ledge.
        constexpr float kFlameRingYd = 9.f;
        constexpr float kFlameRingZ = -229.7f;

        // The bots' walks.
        constexpr float kBotSpeed = 6.f;                    // 7 less the corners
        constexpr std::uint32_t kBotReactMs = 1000;
        constexpr float kPostYd = 2.f;
        constexpr float kLedgeYd = 20.f;
        constexpr float kLedgeOuterYd = 30.f;
        constexpr float kOffLedgeFactor = 1.5f;             // a lava gap lies between the ledge and the outer floor
        constexpr float kChainMissYd = 3.f;                 // inside the 5 yd the director allows
        constexpr float kChainTankYd = 5.f;
        constexpr float kChainTankCostYd = 15.f;
        constexpr std::uint32_t kChainPollMs = 500;
        constexpr float kHammerAsideYd = 4.f;
        constexpr float kHammerInsideYd = 8.f;              // of the hammer's 10
        constexpr std::uint32_t kPoolBots = 2;
        constexpr float kCrowdSlackYd = 2.f;

        // Blaz: the marked bot walks to a post and waits, the others leave the Firesworn alone until it is near him;
        // both at most this long.
        constexpr std::uint32_t kFireswornHoldMs = 25000;
        constexpr std::uint32_t kFireswornWalkMs = 11000;   // the farthest post it is sent to
        constexpr float kFireswornTouchYd = 5.f;            // where it stops and bursts (the kit's MarchSpec)
        constexpr float kFireswornPassYd = 8.f;
        constexpr float kFireswornPostYd = 1.f;             // a post for it is narrower: the burst must be near him
        constexpr float kFireswornBurstYd = 15.f;
        constexpr std::uint32_t kFireswornPollMs = 250;
        constexpr float kFireswornInsideYd = 2.f;           // inside the director's 25
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rise
    // ----------------------------------------------------------------------------------------------------------------

    // Blow() is asked inside the damage hook and only notes. Rise() is the next update's.
    class PhaseGate
    {
    public:
        // True: he keeps 1 health. Every blow until the new bar is set; none after it.
        bool Blow()
        {
            if (_step == Step::Risen)
                return false;

            _step = Step::Rising;
            return true;
        }

        bool Rising() const { return _step == Step::Rising; }
        bool Risen() const { return _step == Step::Risen; }
        void Rise() { _step = Step::Risen; }

    private:
        enum class Step : std::uint8_t
        {
            Heroic,
            Rising,
            Risen
        };
        Step _step = Step::Heroic;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Living Flame
    // ----------------------------------------------------------------------------------------------------------------

    // The n-th pulse (1 on).
    constexpr std::uint32_t LivingFlamePct(std::uint32_t n)
    {
        if (n == 0)
            return 0;

        std::uint64_t const pct = Tune::kFlameFirstPct + std::uint64_t(n - 1) * Tune::kFlameStepPct;
        return pct < Tune::kFlameCeilingPct ? static_cast<std::uint32_t>(pct) : Tune::kFlameCeilingPct;
    }

    class LivingFlame
    {
    public:
        // The pulse due in this step: one at most, on the grid.
        std::optional<std::uint32_t> Step(std::uint32_t diffMs)
        {
            _ms += diffMs;
            if (_ms < NextAtMs())
                return std::nullopt;

            return ++_pulses;
        }

        std::uint32_t Pulses() const { return _pulses; }
        std::uint32_t PhaseMs() const { return _ms; }
        std::uint32_t NextAtMs() const { return (_pulses + 1) * Tune::kFlameEveryMs; }
        // Tests: the next pulse is due now.
        void Hurry() { _ms = std::max(_ms, NextAtMs()); }

    private:
        std::uint32_t _ms = 0;
        std::uint32_t _pulses = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The brands
    // ----------------------------------------------------------------------------------------------------------------

    // `hammerAgeMs`: how long Sulfuras has been in the floor (nullopt: it is not).
    constexpr bool KressHolds(std::optional<std::uint32_t> hammerAgeMs)
    {
        return !hammerAgeMs || *hammerAgeMs < Tune::kKressFromMs || *hammerAgeMs > Tune::kKressToMs;
    }

    // The damage taken with `runes` broken, as a factor.
    constexpr float TakenFactor(std::uint32_t runes)
    {
        return 1.f + float(std::min(runes, kBrandCount) * MoltenCoreKit::TurnTune::kTakenPct) / 100.f;
    }

    // Where the flame of the i-th brand of the turning order burns.
    inline Vec2 FlameSpot(Vec2 him, std::size_t i)
    {
        return DungeonKit::Advance(him, float(i) * DungeonKit::kTwoPi / float(kBrandCount), Tune::kFlameRingYd);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The ledge round his pool
    // ----------------------------------------------------------------------------------------------------------------

    // Dry floor with 4 yd and more to the lava on every side, 17 to 23 yd from him, read from the navmesh. In walking
    // order: the ledge runs from bearing 200 through 0 to 100, and lava lies between 110 and 190.
    inline constexpr std::array<Point3, 14> kPosts{ {
        { 818.f, -841.f, -229.6f, 0.f }, { 822.f, -847.f, -229.2f, 0.f }, { 828.f, -847.f, -229.7f, 0.f },
        { 832.f, -849.f, -229.7f, 0.f }, { 837.f, -849.f, -229.4f, 0.f }, { 852.f, -848.f, -228.4f, 0.f },
        { 856.f, -844.f, -228.5f, 0.f }, { 857.f, -840.f, -228.4f, 0.f }, { 856.f, -833.f, -228.7f, 0.f },
        { 855.f, -826.f, -228.9f, 0.f }, { 851.f, -819.f, -229.1f, 0.f }, { 848.f, -815.f, -229.5f, 0.f },
        { 840.f, -814.f, -229.4f, 0.f }, { 835.f, -813.f, -229.2f, 0.f } } };
    constexpr float kLedgeGapBearing = 150.f / 180.f * DungeonKit::kPi;

    // How far along the ledge `p` is, in radians from the middle of the gap.
    inline float LedgeAt(Vec2 him, Vec2 p)
    {
        float a = std::fmod(DungeonKit::BearingTo(him, p) - kLedgeGapBearing, DungeonKit::kTwoPi);
        return a < 0.f ? a + DungeonKit::kTwoPi : a;
    }

    // A bot's walk from `from` to `to` on the ledge: round the pool, never through it. From the outer floor a guess:
    // the pathfinder knows the way across.
    inline float WalkYd(Vec2 him, Vec2 from, Vec2 to)
    {
        float const straight = DungeonKit::Distance(from, to);
        if (DungeonKit::Distance(him, from) > Tune::kLedgeOuterYd)
            return straight * Tune::kOffLedgeFactor;

        return std::max(straight, std::fabs(LedgeAt(him, from) - LedgeAt(him, to)) * Tune::kLedgeYd);
    }

    constexpr float ReachYd(std::uint32_t ms)
    {
        return ms > Tune::kBotReactMs ? Tune::kBotSpeed * float(ms - Tune::kBotReactMs) / 1000.f : 0.f;
    }

    // The post with the fewest of `others` within `clearYd` that `walker` can reach and `allowed` takes; the nearest
    // among equals.
    template <class Allowed>
    std::optional<std::size_t> PickPost(Vec2 him, Vec2 walker, std::vector<Vec2> const& others, float clearYd,
        float reachYd, Allowed const& allowed)
    {
        std::optional<std::size_t> best;
        std::size_t bestCrowd = 0;
        float bestWalk = 0.f;
        for (std::size_t i = 0; i < kPosts.size(); ++i)
        {
            Vec2 const at = kPosts[i].XY();
            float const walk = WalkYd(him, walker, at);
            if (walk > reachYd || !allowed(at))
                continue;

            std::size_t const crowd = static_cast<std::size_t>(std::count_if(others.begin(), others.end(),
                [at, clearYd](Vec2 const& o) { return DungeonKit::Distance(o, at) < clearYd; }));
            if (!best || crowd < bestCrowd || (crowd == bestCrowd && walk < bestWalk))
            {
                best = i;
                bestCrowd = crowd;
                bestWalk = walk;
            }
        }
        return best;
    }

    inline std::optional<std::size_t> PickPost(Vec2 him, Vec2 walker, std::vector<Vec2> const& others, float clearYd,
        float reachYd)
    {
        return PickPost(him, walker, others, clearYd, reachYd, [](Vec2 /*at*/) { return true; });
    }

    inline bool AcrossHim(Vec2 him, Vec2 a, Vec2 b)
    {
        return DungeonKit::SegmentDistance(a, b, him) <= Tune::kChainMissYd;
    }

    // Theri, both ends led: the two posts that lay the chain across him with the shortest longer walk, off the tank
    // when that costs little. `a` takes the first.
    inline std::optional<std::pair<std::size_t, std::size_t>> PickChainPosts(Vec2 him, Vec2 a, Vec2 b,
        std::optional<Vec2> tank, float reachYd)
    {
        std::optional<std::pair<std::size_t, std::size_t>> best;
        float bestCost = 0.f;
        for (std::size_t i = 0; i < kPosts.size(); ++i)
            for (std::size_t j = 0; j < kPosts.size(); ++j)
            {
                Vec2 const p = kPosts[i].XY();
                Vec2 const q = kPosts[j].XY();
                if (i == j || !AcrossHim(him, p, q))
                    continue;

                float const walk = std::max(WalkYd(him, a, p), WalkYd(him, b, q));
                if (walk > reachYd)
                    continue;

                bool const onTank = tank && DungeonKit::SegmentDistance(p, q, *tank) < Tune::kChainTankYd;
                float const cost = walk + (onTank ? Tune::kChainTankCostYd : 0.f);
                if (!best || cost < bestCost)
                {
                    best = { i, j };
                    bestCost = cost;
                }
            }
        return best;
    }

    // Theri, one end led: the nearest post across him from where the other end (a player) stands.
    inline std::optional<std::size_t> PickAcrossPost(Vec2 him, Vec2 walker, Vec2 other, float reachYd)
    {
        std::optional<std::size_t> best;
        float bestWalk = 0.f;
        for (std::size_t i = 0; i < kPosts.size(); ++i)
        {
            float const walk = WalkYd(him, walker, kPosts[i].XY());
            if (walk <= reachYd && AcrossHim(him, kPosts[i].XY(), other) && (!best || walk < bestWalk))
            {
                best = i;
                bestWalk = walk;
            }
        }
        return best;
    }

    // Kress: the i-th spot in the hammer's circle, one to each side of it as seen from him.
    inline Vec2 HammerSpot(Vec2 him, Vec2 hammer, std::uint32_t i)
    {
        float const side = (i % 2 ? -0.5f : 0.5f) * DungeonKit::kPi;
        return DungeonKit::Advance(hammer, DungeonKit::BearingTo(him, hammer) + side, Tune::kHammerAsideYd);
    }

    // Blaz: the post a marked bot waits on. As PickPost, but never past the Firesworn on the way, and so close to him
    // that even a Firesworn that reaches the bot from outside bursts within `nearYd` of him.
    inline std::optional<std::size_t> PickFireswornPost(Vec2 him, Vec2 walker, Vec2 unit,
        std::vector<Vec2> const& others, float nearYd)
    {
        return PickPost(him, walker, others, Tune::kFireswornBurstYd + Tune::kCrowdSlackYd,
            ReachYd(Tune::kFireswornWalkMs), [him, walker, unit, nearYd](Vec2 at)
            {
                return DungeonKit::Distance(him, at) + Tune::kFireswornPostYd + Tune::kFireswornTouchYd <= nearYd
                    && DungeonKit::SegmentDistance(walker, at, unit) >= Tune::kFireswornPassYd;
            });
    }

    // Is waiting worth it? The Firesworn is not near him yet and its way to its goal (a led bot's: its post) leads
    // past him.
    inline bool HoldFiresworn(Vec2 him, Vec2 unit, Vec2 goal, float nearYd)
    {
        float const inside = nearYd - Tune::kFireswornInsideYd;
        return DungeonKit::Distance(him, unit) > inside && DungeonKit::SegmentDistance(unit, goal, him) <= inside;
    }
}

#endif
