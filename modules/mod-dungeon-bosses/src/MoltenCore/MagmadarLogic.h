/*
 * mod-dungeon-bosses, Molten Core: Magmadar's pure rules and numbers (D2;
 * docs/dungeons/molten-core-magmadar-rework.md; HANDOFF 3.6, 3.7, 3.12). No engine header:
 * tests/mcore_magmadar_test.cpp includes it as it is, and apps/dbc-tools/lib/test_mcore_magmadar.py reads the ids and
 * the numbers out of it.
 *
 * LoopClock is the fight's clock: one 20 s loop from the pull, the howl in every second one. The lanes are where the
 * raid puts its pools and where he breathes: bearings are math angles in degrees (0 north, 90 west, 180 south), and
 * his cave has the whole cone's floor only between 130 and 215 (NM). NextLane names the lane the off tank stands at,
 * BombSpots the marks' places in the one he faces now.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_MAGMADAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_MAGMADAR_LOGIC_H

#include "MoltenCoreKitLogic.h"
#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace McMagmadar
{
    using namespace MoltenCoreRework;
    using MoltenCoreKit::PoolSpot;

    constexpr std::uint32_t kSlot = SLOT_MAGMADAR;

    enum MagmadarSpell : std::uint32_t
    {
        SPELL_BOMB_MARK                 = 225000,   // Lava Bomb: the 4 s mark on a player
        SPELL_POOL_BURN                 = 225001,   // the pool, 25% a second (resolve copy, Fire)
        SPELL_FRENZY                    = 225002,   // on himself, 8 s; an enrage removal takes it off
        SPELL_BREATH_BAR                = 225003,   // Lava Breath: the 2 s bar
        SPELL_BREATH_HIT                = 225004,   // 60% in the cone (resolve copy, Fire)
        SPELL_SCORCHED                  = 225005,   // +50% Fire taken on the tank, 25 s
        SPELL_BURST_HIT                 = 225006,   // 4% to the whole raid a pool (resolve copy, Fire)
        SPELL_BURST_LOOK                = 225007,   // a pool bursts (a stalker casts it on itself)
        SPELL_HOWL_BAR                  = 225008,   // Panic: the 3 s howl
        SPELL_PANIC                     = 225009,   // the flight's fear, 3 s: Magic, ends on any damage
        SPELL_PANIC_HEROIC              = 225010,   // the same, 4 s
        SPELL_FUSE_LOOK                 = 225011,   // heroic: a runner lights a pool
        SPELL_MAGMA_SPIT                = 225012,   // on him: 20% on a melee hit taken
        SPELL_MAGMA_SPIT_BURN           = 225013,   // on the attacker, 3 stacks at most
    };
    constexpr std::uint32_t kSpellFirst = SPELL_BOMB_MARK;
    constexpr std::uint32_t kSpellLast = SPELL_MAGMA_SPIT_BURN;

    // Live tags; 1646 to 1649 are the drills' (G0).
    enum MagmadarTag : std::uint32_t
    {
        TAG_BOMB                        = 1635,
        TAG_POOL                        = 1636,
        TAG_BREATH                      = 1637,
        TAG_BREATH_TANK                 = 1638,
        TAG_BURST                       = 1639,
        TAG_HOWL                        = 1640,
        TAG_FUSE                        = 1641,
        TAG_TANK_SPOT                   = 1642,
    };

    // creature_text groups
    enum MagmadarText : std::uint8_t
    {
        EMOTE_FRENZY                    = 0,        // the stock row
        EMOTE_HOWL                      = 1,
        EMOTE_BREATH                    = 2,
        EMOTE_BOMB                      = 3,
    };

    struct Tune
    {
        static constexpr std::uint32_t kLoopMs = 20000;
        // N1, N2, H3
        static constexpr std::uint32_t kMarksAtMs = 2000;
        static constexpr std::uint32_t kMarkMs = 4000;
        static constexpr std::uint32_t kBombPer = 5;
        static constexpr std::uint32_t kBombPerHeroic = 4;
        static constexpr float kPoolYd = 4.f;
        static constexpr float kPoolPct = 25.f;
        static constexpr std::uint32_t kPoolTickMs = 1000;
        // N3
        static constexpr std::uint32_t kFrenzyAtMs = 12000;
        static constexpr std::uint32_t kFrenzyMs = 8000;
        static constexpr std::uint32_t kFrenzyHastePct = 150;
        // N4
        static constexpr std::uint32_t kBreathAtMs = 18000;
        static constexpr std::uint32_t kBreathCastMs = 2000;
        static constexpr float kBreathAngleDeg = 54.f;
        static constexpr std::uint32_t kBreathLateMs = 500;     // a cone that never answered: the tank's part anyway
        static constexpr float kBreathYd = 35.f;
        static constexpr float kBreathPct = 60.f;
        static constexpr float kBurstPct = 4.f;
        // N5
        static constexpr std::uint32_t kScorchedMs = 25000;
        static constexpr std::uint32_t kScorchedPct = 50;
        // N6, H4
        static constexpr std::uint32_t kHowlEvery = 2;          // loops; the first is the second one
        static constexpr std::uint32_t kHowlAtMs = 7000;
        static constexpr std::uint32_t kHowlCastMs = 3000;
        static constexpr std::uint32_t kPanicMs = 3000;
        static constexpr std::uint32_t kPanicHeroicMs = 4000;
        static constexpr float kRunSpeed = 7.f;                 // yd/s: 21 and 28 yd
        static constexpr float kPanicReachYd = 60.f;            // his whole cave
        // N7: hundredths of a percent a second and stack
        static constexpr std::uint32_t kSpitChancePct = 20;
        static constexpr std::uint32_t kSpitHundredths = 100;
        static constexpr std::uint32_t kSpitTickMs = 1000;
        static constexpr std::uint32_t kSpitMs = 30000;
        static constexpr std::uint32_t kSpitStacks = 3;
        // H1
        static constexpr float kChainYd = 8.f;
        static constexpr std::uint32_t kLinkMs = 200;
        static constexpr std::size_t kBurstLooksAWave = 6;      // stalkers a wave; every burst still hits
        static constexpr float kRaidYd = 120.f;                 // "the whole raid"
        // The brand of Koro: a standard near him, more damage done
        static constexpr float kInspiredPct = 25.f;
        // Bots
        static constexpr std::uint32_t kHowlHintMs = 6000;      // clear ground is looked for this long
        static constexpr std::uint32_t kNextLaneAtMs = 14000;   // the off tank walks to the next lane
        static constexpr float kLaneHeadYd = 8.f;               // a tank's place on the lane (he reaches 14)
        static constexpr float kTankSpotYd = 3.f;
        static constexpr float kBombSpotYd = 2.f;
        static constexpr float kLaneGapYd = 7.f;                // between two bomb spots: inside a chain's reach
        static constexpr float kSpotClearYd = 6.f;              // a spot this near a standing pool is taken
        static constexpr int kLaneFirstDeg = 145;
        static constexpr int kLaneSecondDeg = 200;
        static constexpr int kLaneMinDeg = 130;
        static constexpr int kLaneMaxDeg = 215;
        static constexpr int kLaneStepDeg = 5;
        static constexpr int kLaneApartDeg = 40;                // the off tank stands outside the 27 degree half cone
    };

    constexpr std::uint32_t BombPer(bool heroic) { return heroic ? Tune::kBombPerHeroic : Tune::kBombPer; }
    constexpr std::uint32_t PanicSpell(bool heroic) { return heroic ? SPELL_PANIC_HEROIC : SPELL_PANIC; }
    constexpr std::uint32_t PanicMs(bool heroic) { return heroic ? Tune::kPanicHeroicMs : Tune::kPanicMs; }
    constexpr float FlightYd(bool heroic) { return Tune::kRunSpeed * float(PanicMs(heroic)) / 1000.f; }

    // ----------------------------------------------------------------------------------------------------------------
    // The loop
    // ----------------------------------------------------------------------------------------------------------------

    enum class Beat : std::uint8_t
    {
        Marks,
        HowlHint,       // howl loops: the bots look for clear ground behind them
        Howl,           // howl loops: the bar
        Flight,         // howl loops: it ends, everyone runs
        Frenzy,
        NextLane,
        Breath,
        Land,           // and the next loop begins
    };

    constexpr char const* BeatName(Beat beat)
    {
        switch (beat)
        {
            case Beat::Marks: return "marks";
            case Beat::HowlHint: return "howl-hint";
            case Beat::Howl: return "howl";
            case Beat::Flight: return "flight";
            case Beat::Frenzy: return "frenzy";
            case Beat::NextLane: return "next-lane";
            case Beat::Breath: return "breath";
            case Beat::Land: return "land";
        }
        return "?";
    }

    struct BeatAt
    {
        std::uint32_t atMs;     // in its loop
        Beat beat;
        bool howlOnly;
    };

    inline constexpr std::array<BeatAt, 8> kBeats{ {
        { Tune::kMarksAtMs, Beat::Marks, false },
        { Tune::kHowlAtMs + Tune::kHowlCastMs - Tune::kHowlHintMs, Beat::HowlHint, true },
        { Tune::kHowlAtMs, Beat::Howl, true },
        { Tune::kHowlAtMs + Tune::kHowlCastMs, Beat::Flight, true },
        { Tune::kFrenzyAtMs, Beat::Frenzy, false },
        { Tune::kNextLaneAtMs, Beat::NextLane, false },
        { Tune::kBreathAtMs, Beat::Breath, false },
        { Tune::kLoopMs, Beat::Land, false },
    } };

    // Loops count from 0.
    constexpr bool HowlLoop(std::uint32_t loop)
    {
        return loop % Tune::kHowlEvery == Tune::kHowlEvery - 1;
    }

    // Absolute times since the pull: a late update never moves a later beat.
    class LoopClock
    {
    public:
        std::uint32_t Loop() const { return _loop; }
        Beat Next() const { return kBeats[_index].beat; }
        std::uint32_t NextAtMs() const { return _loop * Tune::kLoopMs + kBeats[_index].atMs; }

        // The beats due by `fightMs`, in order.
        std::vector<Beat> Due(std::uint32_t fightMs)
        {
            std::vector<Beat> out;
            while (fightMs >= NextAtMs())
            {
                out.push_back(Next());
                Step();
            }
            return out;
        }

    private:
        void Step()
        {
            do
            {
                if (++_index < kBeats.size())
                    continue;

                _index = 0;
                ++_loop;
            } while (kBeats[_index].howlOnly && !HowlLoop(_loop));
        }

        std::uint32_t _loop = 0;
        std::size_t _index = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The cone, the pools it touches, the chain
    // ----------------------------------------------------------------------------------------------------------------

    constexpr float Rad(float deg) { return deg * DungeonKit::kPi / 180.f; }

    inline Vec2 Post()
    {
        return { kBossSpots[kSlot].x, kBossSpots[kSlot].y };
    }

    // The breath hits twice over: the registry's cone takes everyone but his victim, and the script the victim, who is
    // also the one the taunt relieves. Both have to mean the same player, so the cone's resolve names him (and where
    // the cone lay) and the script's part waits for it. On two clocks, a taunt between them would burn the old tank
    // twice, the second time Scorched.
    class BreathBlow
    {
    public:
        struct Aim
        {
            std::uint64_t victim = 0;   // raw guid; 0: nobody
            Vec2 at;
            float facing = 0.f;
        };

        // `cone`: the registry took it, so a resolve will come.
        void Cast(bool cone)
        {
            *this = BreathBlow();
            _cone = cone;
        }

        // From the cone's resolve: a note only (rule 11). The first one counts.
        void Resolved(Aim const& aim)
        {
            if (_cone && !_aim)
                _aim = aim;
        }

        // The clock's landing. Before it nothing lands, even with the cone gone a tick early.
        void Due(std::uint32_t nowMs) { _dueMs = nowMs; }

        bool Lands(std::uint32_t nowMs) const
        {
            return _dueMs && (!_cone || _aim || nowMs >= *_dueMs + Tune::kBreathLateMs);
        }

        // Once: whom it hit; nullopt: no cone told.
        std::optional<Aim> Take()
        {
            std::optional<Aim> const aim = _aim;
            *this = BreathBlow();
            return aim;
        }

    private:
        std::optional<Aim> _aim;
        std::optional<std::uint32_t> _dueMs;
        bool _cone = false;
    };

    // The circle of `radius` round `at` meets his cone.
    inline bool ConeTouches(Vec2 source, float facing, Vec2 at, float radius)
    {
        float const dist = DungeonKit::Distance(source, at);
        if (dist > Tune::kBreathYd + radius)
            return false;
        if (dist <= radius)
            return true;

        float const wider = 2.f * std::asin(radius / dist) * 180.f / DungeonKit::kPi;
        return DungeonKit::InFrontalCone(source, facing, at, Tune::kBreathAngleDeg + wider, Tune::kBreathYd, radius);
    }

    inline std::vector<std::uint32_t> PoolsInCone(std::vector<PoolSpot> const& all, Vec2 source, float facing)
    {
        std::vector<std::uint32_t> out;
        for (PoolSpot const& p : all)
            if (ConeTouches(source, facing, p.at, p.radius))
                out.push_back(p.id);
        return out;
    }

    // Every pool that goes when `lit` do: themselves alone on normal, on heroic the whole chain.
    inline std::vector<std::uint32_t> Burned(std::vector<PoolSpot> const& all, std::vector<std::uint32_t> lit,
        bool heroic)
    {
        if (!heroic)
            return lit;

        for (std::size_t i = 0; i < lit.size(); ++i)
            for (PoolSpot const& p : all)
                if (p.id == lit[i])
                {
                    std::vector<std::uint32_t> const next = MoltenCoreKit::PoolsReached(all, p, Tune::kChainYd, lit);
                    lit.insert(lit.end(), next.begin(), next.end());
                    break;
                }
        return lit;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The lanes
    // ----------------------------------------------------------------------------------------------------------------

    // The lane after `current`: the one whose breath burns the most of the pools this breath leaves standing, at least
    // kLaneApartDeg away; a draw goes to the other side's usual lane.
    inline int NextLane(int current, std::vector<PoolSpot> const& pools, Vec2 source, bool heroic)
    {
        std::vector<std::uint32_t> const gone = Burned(pools, PoolsInCone(pools, source, Rad(float(current))), heroic);
        std::vector<PoolSpot> left;
        for (PoolSpot const& p : pools)
            if (std::find(gone.begin(), gone.end(), p.id) == gone.end())
                left.push_back(p);

        int const usual = std::abs(current - Tune::kLaneFirstDeg) >= std::abs(current - Tune::kLaneSecondDeg)
            ? Tune::kLaneFirstDeg : Tune::kLaneSecondDeg;
        int best = usual;
        std::size_t most = 0;
        bool found = false;
        for (int lane = Tune::kLaneMinDeg; lane <= Tune::kLaneMaxDeg; lane += Tune::kLaneStepDeg)
        {
            if (std::abs(lane - current) < Tune::kLaneApartDeg)
                continue;

            std::size_t const n = Burned(left, PoolsInCone(left, source, Rad(float(lane))), heroic).size();
            if (!found || n > most || (n == most && std::abs(lane - usual) < std::abs(best - usual)))
            {
                best = lane;
                most = n;
                found = true;
            }
        }
        return best;
    }

    inline Vec2 LaneHead(Vec2 source, int lane)
    {
        return DungeonKit::Advance(source, Rad(float(lane)), Tune::kLaneHeadYd);
    }

    // `count` places for the marks in `lane`, the middle line first, then outward: on the floor, inside the cone, 7 yd
    // apart (on heroic one line of fire), off the standing pools while there is room.
    inline std::vector<Vec2> BombSpots(Vec2 source, int lane, std::size_t count, std::vector<PoolSpot> const& pools)
    {
        struct Cell
        {
            float out;
            float side;
        };
        constexpr float g = Tune::kLaneGapYd;
        constexpr std::array<Cell, 13> kCells{ {
            { 22.f, 0.f }, { 29.f, 0.f }, { 15.f, 0.f }, { 22.f, g }, { 22.f, -g }, { 29.f, g }, { 29.f, -g },
            { 15.f, g }, { 15.f, -g }, { 29.f, 2.f * g }, { 29.f, -2.f * g }, { 22.f, 2.f * g }, { 22.f, -2.f * g },
        } };
        DungeonKit::Arena const room = ArenaFor(kSlot);
        float const facing = Rad(float(lane));
        std::vector<Vec2> clean;
        std::vector<Vec2> taken;
        for (Cell const& c : kCells)
        {
            Vec2 const at = DungeonKit::Advance(DungeonKit::Advance(source, facing, c.out),
                facing + DungeonKit::kPi / 2.f, c.side);
            if (!room.Contains(at, kBossSpots[kSlot].z))
                continue;

            bool const free = std::none_of(pools.begin(), pools.end(), [&at](PoolSpot const& p)
            {
                return DungeonKit::Distance(p.at, at) < Tune::kSpotClearYd;
            });
            (free ? clean : taken).push_back(at);
        }
        clean.insert(clean.end(), taken.begin(), taken.end());
        if (clean.size() > count)
            clean.resize(count);
        return clean;
    }
}

#endif
