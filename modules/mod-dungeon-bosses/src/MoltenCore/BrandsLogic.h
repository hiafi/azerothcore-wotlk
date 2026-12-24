/*
 * mod-dungeon-bosses, Molten Core (map 409): the pure rules of the seven carried brands (WP KT-MC; HANDOFF 3.12, 7.7
 * a to d, section 10 #2 and #21; the brand sections of the seven boss files; the turning table of
 * docs/dungeons/molten-core-ragnaros-rework.md). No engine header: tests/mcore_brands_test.cpp includes it as it is.
 *
 * The schedule. A pull's beats stand on a fixed grid: the first at 0:10, then one every 30 s (hard mode phase: 0:05,
 * every 20 s). At a beat the next held brand is due. While the fight is busy it waits, at most 5 s, then it fires
 * whatever the fight does; the grid does not move with it. Which brand is next is MoltenCoreRework.h's
 * NextBrand (kill order, the position kept between pulls). A due brand that a pull's end cuts off has not fired: it is
 * the next pull's first.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_BRANDS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_BRANDS_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace MoltenCoreKit
{
    // The brands, their bits, names, kill order and cycle are WP-S0's (MoltenCoreRework.h).
    using namespace MoltenCoreRework;

    // The hard mode phase's fixed order (the table of the Ragnaros file), packed as a kill order.
    inline constexpr std::array<Brand, kBrandCount> kTurnOrder{ BRAND_ZETH, BRAND_KORO, BRAND_THERI, BRAND_KRESS,
        BRAND_BLAZ, BRAND_MAZJ, BRAND_MOHN };

    inline std::uint32_t TurnOrderPacked()
    {
        std::uint32_t packed = 0;
        for (Brand const b : kTurnOrder)
            packed = AddKill(packed, b);
        return packed;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The schedule
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t kBrandFirstMs = 10000;
    constexpr std::uint32_t kBrandPeriodMs = 30000;
    constexpr std::uint32_t kBrandMaxWaitMs = 5000;
    constexpr std::uint32_t kTurnFirstMs = 5000;        // hard mode phase
    constexpr std::uint32_t kTurnPeriodMs = 20000;

    struct BrandScheduleSpec
    {
        std::uint32_t firstMs = kBrandFirstMs;
        std::uint32_t periodMs = kBrandPeriodMs;
        std::uint32_t maxWaitMs = kBrandMaxWaitMs;
    };

    class BrandSchedule
    {
    public:
        struct Fired
        {
            std::uint32_t brand = BRAND_NONE;
            std::uint32_t dueMs = 0;        // its beat
            std::uint32_t atMs = 0;         // when it fired
        };

        // `order`: the packed kill order (KillOrderOf). `held`: the brands that fire in this fight. `last`: the last
        // brand fired (BRAND_NONE: none yet).
        void Start(BrandScheduleSpec const& spec, std::uint32_t order, std::uint32_t held, std::uint32_t last)
        {
            _spec = spec;
            _order = order;
            _held = held;
            _last = last;
            _clock = 0;
            _nextBeat = spec.firstMs;
            _due.reset();
            _waiting.clear();
            _running = true;
        }

        void Stop()
        {
            _running = false;
            _held = 0;
            _due.reset();
            _waiting.clear();
        }

        // A brand that stops firing (its rune broken); a due or waiting one goes with it.
        void Retire(std::uint32_t b)
        {
            _held &= ~BrandBit(b);
            if (_due && _due->brand == b)
                _due.reset();
            std::erase_if(_waiting, [b](Fired const& w) { return w.brand == b; });
        }

        // The brands that fire in this step. `busy(brand)`: the fight has no room for it now (waited out for at most
        // maxWaitMs). `holds(brand)`: it keeps its turn for as long as this says so, without a limit, and the beats
        // after it go on (the hard mode's Kress waits for the hammer).
        template <class Busy, class Holds>
        std::vector<Fired> Update(std::uint32_t diffMs, Busy&& busy, Holds&& holds)
        {
            std::vector<Fired> out;
            if (!_running)
                return out;
            _clock += diffMs;

            std::erase_if(_waiting, [&](Fired& w)
            {
                if (holds(w.brand))
                    return false;
                w.atMs = _clock;
                out.push_back(w);
                return true;
            });

            while (_clock >= _nextBeat)
            {
                std::uint32_t const beat = _nextBeat;
                _nextBeat += std::max<std::uint32_t>(1, _spec.periodMs);
                if (_due)
                    continue;       // a wait longer than the period (never with the shipped numbers): one at a time
                std::uint32_t const next = NextBrand(_held, _order, _last);
                if (next == BRAND_NONE)
                    continue;
                if (holds(next))
                {
                    _last = next;   // its turn is taken; the cycle goes on past it
                    bool const queued = std::any_of(_waiting.begin(), _waiting.end(), [next](Fired const& w)
                    {
                        return w.brand == next;
                    });
                    if (!queued)
                        _waiting.push_back({ next, beat, 0 });
                    continue;
                }
                _due = Fired{ next, beat, 0 };
            }

            if (_due && (!busy(_due->brand) || _clock >= _due->dueMs + _spec.maxWaitMs))
            {
                _due->atMs = _clock;
                _last = _due->brand;
                out.push_back(*_due);
                _due.reset();
            }
            return out;
        }

        bool Running() const { return _running; }
        std::uint32_t ClockMs() const { return _clock; }
        std::uint32_t Held() const { return _held; }
        std::uint32_t Last() const { return _last; }
        std::optional<Fired> Due() const { return _due; }
        std::uint32_t NextBeatMs() const { return _nextBeat; }

    private:
        BrandScheduleSpec _spec;
        std::vector<Fired> _waiting;
        std::optional<Fired> _due;
        std::uint32_t _order = 0;
        std::uint32_t _held = 0;
        std::uint32_t _last = BRAND_NONE;
        std::uint32_t _clock = 0;
        std::uint32_t _nextBeat = 0;
        bool _running = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Busy windows (HANDOFF 3.12's table)
    // ----------------------------------------------------------------------------------------------------------------

    // [fromMs, toMs) of every loop of `loopMs`, on loops skip, skip + every, skip + 2 * every... (0-based).
    struct BusyWindow
    {
        std::uint32_t loopMs = 0;
        std::uint32_t fromMs = 0;
        std::uint32_t toMs = 0;
        std::uint32_t every = 1;
        std::uint32_t skip = 0;
    };

    constexpr bool InWindow(BusyWindow const& w, std::uint32_t ms)
    {
        if (!w.loopMs)
            return ms >= w.fromMs && ms < w.toMs;       // once
        std::uint32_t const loop = ms / w.loopMs;
        std::uint32_t const at = ms % w.loopMs;
        if (at < w.fromMs || at >= w.toMs || loop < w.skip)
            return false;
        return (loop - w.skip) % std::max<std::uint32_t>(1, w.every) == 0;
    }

    template <std::size_t N>
    constexpr bool InWindows(std::array<BusyWindow, N> const& windows, std::uint32_t ms)
    {
        for (BusyWindow const& w : windows)
            if (InWindow(w, ms))
                return true;
        return false;
    }

    // The windows a boss reads from its own loop's clock (`ms` since its loops began: the pull, unless noted). The
    // first howl loop of Magmadar is his second one ("every second loop"); it lasts to 0:14, the end of a heroic run.
    inline constexpr std::array<BusyWindow, 3> kBusyMagmadar{ { { 20000, 2000, 6000 }, { 20000, 17000, 20000 },
        { 20000, 7000, 14000, 2, 1 } } };
    inline constexpr std::array<BusyWindow, 1> kBusyShazzrah{ { { 30000, 0, 9000 } } };
    inline constexpr std::array<BusyWindow, 1> kBusyGeddon{ { { 30000, 20000, 28000 } } };     // and BombEnding
    inline constexpr std::array<BusyWindow, 2> kBusySulfuron{ { { 60000, 12000, 14000 }, { 60000, 42000, 44000 } } };
    inline constexpr std::array<BusyWindow, 1> kBusyGolemagg{ { { 0, 10000, 20000 } } };       // ms into a Molten
    inline constexpr std::array<BusyWindow, 1> kBusyGehennas{ { { 0, 0, 3000 } } };            // ms into a Drought
    inline constexpr std::array<BusyWindow, 1> kBusySmash{ { { 30000, 10000, 13000 } } };      // Ragnaros, his clock

    // The last 3 s of a fuse, a trade, a throw: `leftMs` to the event.
    constexpr bool EndingSoon(std::uint32_t leftMs, std::uint32_t windowMs = 3000)
    {
        return leftMs > 0 && leftMs <= windowMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (the brand sections; every percent is of the reference row)
    // ----------------------------------------------------------------------------------------------------------------

    struct BrandTune
    {
        // Kress: Kindling
        static constexpr std::uint32_t kKressPer = 5;           // 1 per 5 players
        static constexpr std::uint32_t kKressMarkMs = 4000;
        static constexpr float kKressRadius = 4.f;
        static constexpr float kKressPct = 25.f;                // a second inside
        static constexpr std::uint32_t kKressLifeMs = 60000;
        // Mohn: Gehennas' Curse, carried
        static constexpr std::uint32_t kMohnStacks = 2;
        static constexpr std::uint32_t kMohnCap = 5;            // his own fight: 10, his own spell
        static constexpr std::uint32_t kMohnPerFire = 1;
        static constexpr std::uint32_t kMohnPerDispel = 3;
        static constexpr std::int32_t kMohnHealingPct = -10;    // a stack
        // Blaz: a marching Firesworn
        static constexpr float kBlazRiseYd = 20.f;
        static constexpr std::uint32_t kBlazHealthPerPlayer = 5000;
        static constexpr float kBlazTouchPct = 60.f;
        static constexpr float kBlazKillPct = 40.f;
        // Zeth: one Living Bomb
        static constexpr std::uint32_t kZethFuseMs = 8000;
        static constexpr float kZethRadius = 15.f;
        static constexpr float kZethPct = 60.f;
        static constexpr float kZethCarrierPct = 30.f;
        // Mazj: a portal pair
        static constexpr std::uint32_t kMazjWarnMs = 3000;
        static constexpr std::uint32_t kMazjMarkMs = 4000;      // hard mode phase only: marked ahead
        static constexpr float kMazjRadius = 10.f;
        static constexpr float kMazjPct = 40.f;
        // Koro: a spear, then a standard
        static constexpr std::uint32_t kKoroLifeMs = 60000;
        // Theri: a burning chain
        static constexpr std::uint32_t kTheriLifeMs = 10000;
        static constexpr std::uint32_t kTheriWarnMs = 2000;     // of its life: it is seen, but burns nobody yet
        static constexpr float kTheriWidth = 2.f;
        static constexpr float kTheriPct = 40.f;
        static constexpr float kTheriTogetherYd = 6.f;          // the pair's bots gather within this
    };

    // The hard mode phase's conditions (section 7 #19 A: 25 yd from his center, melee range).
    struct TurnTune
    {
        static constexpr float kNearYd = 25.f;
        static constexpr std::uint32_t kChainMs = 3000;         // the chain lies across him this long
        static constexpr float kChainAcrossYd = 5.f;            // "across him": within this of his center line
        static constexpr std::uint32_t kCleanMs = 10000;        // Mohn: nobody cursed this long after it fired
        static constexpr std::uint32_t kTakenPct = 15;          // a rune, stacking (D10H's own aura)
    };

    // The kill order row of Blaz's Firesworn is missing: a boss's Describe replaced the descriptor that had it.
    constexpr bool WantsFireswornRow(std::uint32_t held, bool marching, bool hasRow)
    {
        return !hasRow && (marching || (held & BrandBit(BRAND_BLAZ)) != 0);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Who a brand picks (HANDOFF 3.12, 7.7 d; rule 6)
    // ----------------------------------------------------------------------------------------------------------------

    struct BrandCandidate
    {
        std::uint64_t id = 0;
        bool tank = false;      // some enemy of the fight is on them
        bool marked = false;    // carries a boss mark or another brand
    };

    // `count` distinct picks at random, players without a mark first; at most one tank among them, and a marked player
    // only when nobody else is left. `rand(n)` returns [0, n). Fewer when fewer qualify.
    template <class Rand>
    std::vector<std::uint64_t> PickBranded(std::vector<BrandCandidate> pool, std::uint32_t count, Rand&& rand)
    {
        std::vector<std::uint64_t> out;
        bool tankTaken = false;
        for (bool const marked : { false, true })
        {
            std::vector<BrandCandidate> tier;
            for (BrandCandidate const& c : pool)
                if (c.marked == marked)
                    tier.push_back(c);
            while (out.size() < count && !tier.empty())
            {
                std::size_t const i = static_cast<std::size_t>(rand(static_cast<std::uint32_t>(tier.size())))
                    % tier.size();
                BrandCandidate const pick = tier[i];
                tier.erase(tier.begin() + static_cast<std::ptrdiff_t>(i));
                if (pick.tank && tankTaken)
                    continue;
                tankTaken = tankTaken || pick.tank;
                out.push_back(pick.id);
            }
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The registry's budget (rule 7; section 10 #5: 256 mechanics a map)
    // ----------------------------------------------------------------------------------------------------------------

    // Registry mechanics the seven brands hold if each of them has fired and none is over yet: with all seven held
    // one brand comes back every 210 s (hard mode phase: 140 s), so nothing overlaps itself. The real count is lower:
    // only Kress and Koro last longer than 30 s. (A single brand held fires every 30 s: Koro then overlaps itself.)
    constexpr std::uint32_t PeakBrandMechanics(std::uint32_t kressMarks)
    {
        std::uint32_t const kress = kressMarks + 1;     // the marks' circles, one ZoneSet for every pool
        std::uint32_t const mohn = 0;                   // an aura
        std::uint32_t const blaz = 2;                   // the marcher's Flee circle, then its burst
        std::uint32_t const zeth = 1;                   // the RunOut
        std::uint32_t const mazj = 2;                   // two circles
        std::uint32_t const koro = 2 + 1;               // the spear's circle or the pull's Soak, the flight's
                                                        // circle; one ZoneSet for the burning ground
        std::uint32_t const theri = 2;                  // the chain's Line, the pair's Stack
        return kress + mohn + blaz + zeth + mazj + koro + theri;
    }
}

#endif
