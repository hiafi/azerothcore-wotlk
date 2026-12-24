/*
 * mod-dungeon-bosses, Molten Core: Baron Geddon's pure rules and numbers (D6;
 * docs/dungeons/molten-core-baron-geddon-rework.md). No engine header: tests/mcore_geddon_test.cpp includes it as it
 * is. The DT twin is source/npcs/molten_core/geddon.py; lib/test_mcore_geddon.py pins both sides.
 *
 * Every percent is of the reference row. Times are the fight's clock (RaidBossAI::FightMs()).
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_GEDDON_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_GEDDON_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <tuple>
#include <vector>

namespace McGeddon
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_GEDDON;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (geddon.py)
    // ----------------------------------------------------------------------------------------------------------------
    enum Spells : std::uint32_t
    {
        SPELL_BOMB              = 225320,   // the fuse on a carrier
        SPELL_BOMB_BLAST        = 225321,   // 60% to everyone else within 15 yd
        SPELL_BOMB_SELF         = 225322,   // 30% to the carrier
        SPELL_BOMB_RAID         = 225323,   // 5% to the raid (BombRaidPct)
        SPELL_BOMB_LOOK         = 225324,   // the Explosion, on the carrier
        SPELL_BOMB_JUMP         = 225325,   // the bomb's flight to the next carrier
        SPELL_SCORCHED          = 225326,
        SPELL_IGNITE            = 225327,
        SPELL_SEARED            = 225328,
        SPELL_INFERNO           = 225329,   // the state on him
        SPELL_INFERNO_PULSE     = 225330,   // a pulse's look
        SPELL_INFERNO_HIT       = 225331,
        SPELL_ARMAGEDDON        = 225332,   // the 8 s bar
        SPELL_ARMAGEDDON_HIT    = 225333,
        SPELL_ARMAGEDDON_LOOK   = 225334,
        SPELL_WAVE_LOOK         = 225335,   // he breathes the wave out
        SPELL_LAVA_HIT          = 225336,
        SPELL_LAVA_FLOOR        = 225337,   // a 17 yd tile
        SPELL_LAVA_FLOOR_SMALL  = 225338,   // a 12 yd tile
    };
    constexpr std::uint32_t kSpellFirst = 225320;
    constexpr std::uint32_t kSpellLast = 225338;

    enum Texts : std::uint8_t
    {
        EMOTE_SERVICE           = 0,        // stock, Armageddon
        EMOTE_BOMB              = 1,
        EMOTE_INFERNO           = 2,
        EMOTE_WAVE              = 3,
    };

    enum Tags : std::uint32_t
    {
        TAG_BOMB                = 1695,     // the carrier's circle
        TAG_CATCH               = 1696,     // the bots' catch marker
        TAG_KEEP_CLEAR          = 1697,     // the bots' ring round a carrier
        TAG_CARRY_SPOT          = 1698,     // where a bot carrier holds
        TAG_MISTAKE             = 1699,     // heroic: a mistake bomb
        TAG_BOMB_RAID           = 1700,
        TAG_INFERNO             = 1701,     // the circle
        TAG_INFERNO_HIT         = 1702,     // a pulse
        TAG_ARMAGEDDON          = 1703,
        TAG_LAVA                = 1704,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers
    // ----------------------------------------------------------------------------------------------------------------
    struct Tune
    {
        static constexpr std::uint32_t kInspiredPct = 25;       // the brand of Koro (rule 3)

        // N1 to N3
        static constexpr std::uint32_t kBombPer = 20;           // 1 per 20 players, each time
        static constexpr std::uint32_t kBombFirstMs = 10000;
        static constexpr std::uint32_t kBombEveryMs = 75000;
        static constexpr std::uint32_t kEveryWaveFrom = 16;     // fewer players: a new bomb every second wave only
        static constexpr std::uint32_t kStaggerMs = 4000;       // the second bomb of a wave lands this much later
        static constexpr std::uint32_t kFuseMs = 8000;
        static constexpr std::uint32_t kArrivalFuseMs = 3000;   // nobody in reach: 60% wants 3 s of warning
        static constexpr float kBombYd = 15.f;
        static constexpr float kBombPct = 60.f;
        static constexpr float kBombSelfPct = 30.f;
        static constexpr float kBombRaidPct = 5.f;              // shared by the bombs of a wave: 2.5% each at 40
        static constexpr float kJumpYd = 40.f;
        static constexpr std::uint32_t kScorchedMs = 20000;
        static constexpr float kThrowSpeedZ = 15.f;             // 5.8 yd up: a fall that short hurts nobody

        // N4
        static constexpr std::uint32_t kIgniteAtMs = 5000;
        static constexpr std::uint32_t kLoopMs = 30000;
        static constexpr std::uint32_t kIgnitePer = 5;
        static constexpr float kIgnitePct = 3.f;                // a tick, of health and of mana
        static constexpr std::uint32_t kIgniteTickMs = 2000;
        static constexpr std::uint32_t kIgniteMs = 20000;

        // N5
        static constexpr std::uint32_t kSearedPct = 8;          // a stack
        static constexpr std::uint32_t kSearedMs = 15000;
        static constexpr std::uint32_t kSearedSwapAt = 5;
        static constexpr std::uint32_t kSearedMax = 50;         // a ceiling, not a rule of the fight

        // N6
        static constexpr std::uint32_t kArmageddonMs = 8000;
        static constexpr float kArmageddonYd = 30.f;
        static constexpr float kArmageddonPct = 100.f;

        // N7
        static constexpr std::uint32_t kInfernoAtMs = 20000;
        static constexpr std::uint32_t kInfernoMs = 8000;
        static constexpr std::uint32_t kInfernoTickMs = 1000;
        static constexpr float kInfernoYd = 20.f;

        // H8
        static constexpr std::uint32_t kWaveAtMs = 20000;
        static constexpr std::uint32_t kWaveWarnMs = 5000;
        static constexpr std::uint32_t kWaveFloodMs = 20000;
        static constexpr std::uint32_t kWaveTickMs = 1000;
        static constexpr float kWaveArcDeg = 120.f;
        static constexpr float kWavePct = 30.f;
        static constexpr float kWaveZYd = 15.f;                 // the room falls 13 yd from end to end
        static constexpr std::uint32_t kWaveRollMs = 700;       // the far tiles come this much after the near one

        // The walk
        static constexpr float kWalkSpeed = 8.f;                // yd a second
        static constexpr std::uint32_t kWalkMaxMs = 40000;
        static constexpr std::uint32_t kCalmMs = 60000;         // he starts no fight this long after he settled

        // The bots' lines
        static constexpr float kCatchYd = 18.f;                 // the catch marker from the carrier
        static constexpr float kCatchRadius = 1.5f;
        static constexpr float kHoldRadius = 2.f;
        static constexpr float kKeepClearYd = 22.f;
        static constexpr float kKeepClearTightYd = 20.f;        // from the third bomb on: the floor is short
        static constexpr float kFromHimYd = 26.f;               // the lines stay out of Inferno and off the melee
        static constexpr float kPadMarginYd = 2.f;              // from the room's edge
        static constexpr float kLavaMarginYd = 2.f;
        static constexpr float kBotSpeed = 7.f;
        static constexpr float kStrayYd = 4.f;                  // a carrier this far off its spot: planned again
        static constexpr std::uint32_t kReplanMs = 1000;
        static constexpr std::uint32_t kReplanUntilMs = 2500;   // not with less than this on the fuse
    };

    inline constexpr std::array<float, 8> kInfernoPct{ { 5.f, 5.f, 10.f, 10.f, 20.f, 20.f, 30.f, 50.f } };
    static_assert(kInfernoPct.size() * Tune::kInfernoTickMs == Tune::kInfernoMs);

    // A clock that strikes at first, first + every, ... struck in `(from, to]`.
    constexpr bool Strikes(std::uint32_t from, std::uint32_t to, std::uint32_t first, std::uint32_t every)
    {
        if (to < first || to <= from)
            return false;
        return from < first || (to - first) / every != (from - first) / every;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bombs' clocks
    // ----------------------------------------------------------------------------------------------------------------

    struct NewBomb
    {
        std::uint32_t at = 0;
        std::uint32_t wave = 0;
        std::uint32_t index = 0;        // in its wave
    };

    // A bomb needs four carriers in turn: under 16 players only every second wave brings one.
    constexpr std::uint32_t WaveStep(std::uint32_t players) { return players < Tune::kEveryWaveFrom ? 2 : 1; }

    // The raid's damage a second stays that of 20 players, however many bombs are up.
    constexpr float BombRaidPct(std::uint32_t perWave)
    {
        return Tune::kBombRaidPct / static_cast<float>(std::max<std::uint32_t>(perWave, 1));
    }

    // The bombs that land in `(from, to]` with `perWave` a wave, in every `step`-th wave.
    inline std::vector<NewBomb> NewBombs(std::uint32_t from, std::uint32_t to, std::uint32_t perWave,
        std::uint32_t step = 1)
    {
        std::vector<NewBomb> out;
        for (std::uint32_t wave = 0; Tune::kBombFirstMs + wave * Tune::kBombEveryMs <= to; wave += step)
            for (std::uint32_t k = 0; k < perWave; ++k)
            {
                std::uint32_t const at = Tune::kBombFirstMs + wave * Tune::kBombEveryMs + k * Tune::kStaggerMs;
                if (at > from && at <= to)
                    out.push_back({ at, wave, k });
            }
        return out;
    }

    // How many bombs are up at `ms`.
    constexpr std::uint32_t BombsBy(std::uint32_t ms, std::uint32_t perWave)
    {
        std::uint32_t n = 0;
        for (std::uint32_t at = Tune::kBombFirstMs; at <= ms; at += Tune::kBombEveryMs)
            for (std::uint32_t k = 0; k < perWave; ++k)
                n += at + k * Tune::kStaggerMs <= ms;
        return n;
    }

    // When a bomb explodes that should at `wanted`: the first second from there on that no other bomb has ("each bomb
    // on its own second"), looking one fuse ahead. With every second taken: `wanted`.
    inline std::uint32_t FreeSecond(std::uint32_t wanted, std::vector<std::uint32_t> const& others)
    {
        for (std::uint32_t at = wanted; at < wanted + Tune::kFuseMs; at += 1000)
        {
            bool const taken = std::any_of(others.begin(), others.end(), [at](std::uint32_t other)
            {
                std::uint32_t const apart = (other > at ? other - at : at - other) % Tune::kFuseMs;
                return std::min(apart, Tune::kFuseMs - apart) < 500;
            });
            if (!taken)
                return at;
        }
        return wanted;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Who is next
    // ----------------------------------------------------------------------------------------------------------------

    struct JumpCandidate
    {
        float yd = 0.f;                 // from the Explosion
        bool scorched = false;
        bool carries = false;           // a bomb already, of either sort
        bool hisTank = false;
        bool outOfPlay = false;
    };

    // Whether `who` has a bomb, asked while the one that `old` carried jumps. Two bombs of one update: the second's
    // carrier has no aura any more and is not Scorched yet, but still holds a line (`holders`), and is passed over.
    template <class Id>
    bool HasBomb(Id const& who, Id const& old, bool armed, std::vector<Id> const& holders)
    {
        return armed || (who != old && std::find(holders.begin(), holders.end(), who) != holders.end());
    }

    // The Explosions of one update: every jump first, so that whoever takes a bomb is not given a mistake's on top,
    // then what each Explosion did. A lost carrier's bomb jumps but never exploded.
    template <class Blast, class JumpFn, class HitFn>
    void ResolveBlasts(std::vector<Blast> const& blasts, JumpFn&& jump, HitFn&& hit)
    {
        for (Blast const& blast : blasts)
            if (!blast.mistake)
                jump(blast);
        for (Blast const& blast : blasts)
            if (!blast.lost)
                hit(blast);
    }

    // The nearest within 40 yd who may take it (nullopt: it goes to a random player).
    inline std::optional<std::size_t> PickNearest(std::vector<JumpCandidate> const& all)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            JumpCandidate const& c = all[i];
            if (c.scorched || c.carries || c.hisTank || c.outOfPlay || c.yd > Tune::kJumpYd)
                continue;
            if (!best || c.yd < all[*best].yd)
                best = i;
        }
        return best;
    }

    // The random player it goes to instead: one who is not Scorched while there is one. nullopt: nobody can carry it.
    template <class Rand>
    std::optional<std::size_t> PickStray(std::vector<JumpCandidate> const& all, Rand&& rand)
    {
        for (bool const scorched : { false, true })
        {
            std::vector<std::size_t> pool;
            for (std::size_t i = 0; i < all.size(); ++i)
                if (all[i].scorched == scorched && !all[i].carries && !all[i].hisTank && !all[i].outOfPlay)
                    pool.push_back(i);
            if (!pool.empty())
                return pool[rand(std::uint32_t(pool.size())) % pool.size()];
        }
        return std::nullopt;
    }

    // The order a bot is sent to catch in.
    enum class Duty : std::uint8_t
    {
        Healer,
        Ranged,
        OffTank,
        Melee,
    };

    struct CatchCandidate
    {
        Duty duty = Duty::Melee;
        std::uint32_t scorchedMs = 0;   // left on them
        bool busy = false;              // carries a bomb or catches another
        bool hisTank = false;
        float yd = 0.f;                 // to the catch marker
    };

    // Who catches a bomb with `fuseMs` left. Scorched players whose burn ends before it explodes count.
    inline std::optional<std::size_t> PickCatcher(std::vector<CatchCandidate> const& all, std::uint32_t fuseMs)
    {
        float const reach = Tune::kBotSpeed * float(fuseMs > 1000 ? fuseMs - 1000 : 0) / 1000.f;
        std::optional<std::size_t> best;
        auto const rank = [reach](CatchCandidate const& c)
        {
            return std::tuple<bool, std::uint8_t, float>{ c.yd > reach, std::uint8_t(c.duty), c.yd };
        };
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            CatchCandidate const& c = all[i];
            if (c.busy || c.hisTank || (c.scorchedMs && c.scorchedMs + 500 > fuseMs))
                continue;
            if (!best || rank(c) < rank(all[*best]))
                best = i;
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lava Wave
    // ----------------------------------------------------------------------------------------------------------------

    // The three thirds: west, south and north of him. Fixed, so that "the same one" means something.
    inline constexpr std::array<float, 3> kSectorBearing{ { DungeonKit::kPi / 2.f, DungeonKit::kPi * 7.f / 6.f,
        DungeonKit::kPi * 11.f / 6.f } };
    constexpr std::uint32_t kNoSector = 3;

    // Never the last one: `roll` picks among the others.
    constexpr std::uint32_t NextSector(std::uint32_t last, std::uint32_t roll)
    {
        return last >= kSectorBearing.size() ? roll % std::uint32_t(kSectorBearing.size()) : (last + 1 + roll % 2) % 3;
    }

    struct Sector
    {
        Vec2 apex;
        float bearing = 0.f;
    };

    // `p` in the sector or within `marginYd` of its edge.
    inline bool InSector(Sector const& s, Vec2 p, float marginYd = 0.f)
    {
        float const yd = DungeonKit::Distance(s.apex, p);
        if (yd <= marginYd || yd < 0.01f)
            return true;
        float diff = std::fabs(DungeonKit::BearingTo(s.apex, p) - s.bearing);
        if (diff > DungeonKit::kPi)
            diff = DungeonKit::kTwoPi - diff;
        float const past = diff - Tune::kWaveArcDeg * DungeonKit::kPi / 360.f;
        if (past <= 0.f)
            return true;
        return past < DungeonKit::kPi / 2.f && yd * std::sin(past) < marginYd;
    }

    // As far as the room goes from `apex`, so the shape ends at the walls.
    inline float WaveLength(Arena const& room, Vec2 apex)
    {
        float yd = 20.f;
        for (ArenaRegion const& r : room.regions)
            for (Vec2 const& corner : r.polygon)
                yd = std::max(yd, DungeonKit::Distance(apex, corner));
        return yd + 2.f;
    }

    struct Tile
    {
        Vec2 at;
        bool small = false;
        std::uint32_t afterMs = 0;
    };

    // The lava's look: one small tile near him, two large ones behind it. A tile whose middle is past the wall is left
    // out; the drawn sector is the exact edge.
    inline std::vector<Tile> TilesOf(Sector const& s, Arena const& room)
    {
        std::vector<Tile> out;
        float const side = DungeonKit::kPi / 6.f;
        for (Tile const& t : { Tile{ DungeonKit::Advance(s.apex, s.bearing, 14.f), true, 0 },
            Tile{ DungeonKit::Advance(s.apex, s.bearing - side, 34.f), false, Tune::kWaveRollMs },
            Tile{ DungeonKit::Advance(s.apex, s.bearing + side, 34.f), false, Tune::kWaveRollMs } })
            if (std::any_of(room.regions.begin(), room.regions.end(), [&t](ArenaRegion const& r)
                { return r.ContainsPlane(t.at); }))
                out.push_back(t);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' lines: where a carrier holds and where the next one stands
    // ----------------------------------------------------------------------------------------------------------------

    inline bool InRoom(Arena const& room, Vec2 p, float marginYd)
    {
        for (ArenaRegion const& r : room.regions)
        {
            if (!r.ContainsPlane(p))
                continue;
            float edge = std::numeric_limits<float>::max();
            for (std::size_t i = 0, j = r.polygon.size() - 1; i < r.polygon.size(); j = i++)
                edge = std::min(edge, DungeonKit::SegmentDistance(r.polygon[j], r.polygon[i], p));
            if (edge >= marginYd)
                return true;
        }
        return false;
    }

    // What the floor holds besides the line that is planned.
    struct Floor
    {
        Vec2 boss;
        std::vector<Vec2> carriers;         // the other bombs, mistakes too
        std::vector<Vec2> catches;          // the other lines' catch markers
        std::optional<Sector> lava;
    };

    float constexpr kNoPad = 1e9f;

    // What is wrong with a bomb, or the one waiting for it, at `p`; kNoPad: not there at all.
    inline float PadCost(Arena const& room, Floor const& floor, Vec2 p)
    {
        if (!InRoom(room, p, Tune::kPadMarginYd) || (floor.lava && InSector(*floor.lava, p, Tune::kLavaMarginYd)))
            return kNoPad;
        float cost = 0.f;
        float const him = DungeonKit::Distance(floor.boss, p);
        if (him < Tune::kFromHimYd)
            cost += (Tune::kFromHimYd - him) * 10.f;
        for (Vec2 const& c : floor.carriers)
        {
            float const yd = DungeonKit::Distance(c, p);
            if (yd < Tune::kBombYd + 1.f)
                cost += 1000.f;
            if (yd < Tune::kKeepClearYd)
                cost += (Tune::kKeepClearYd - yd) * 20.f;
        }
        // Nearer to this one than its own carrier is: that bomb would jump the wrong way.
        for (Vec2 const& c : floor.catches)
        {
            float const yd = DungeonKit::Distance(c, p);
            if (yd < Tune::kBombYd + 1.f)
                cost += (Tune::kBombYd + 1.f - yd) * 20.f;
        }
        return cost;
    }

    struct Pad
    {
        Vec2 at;
        float cost = kNoPad;
    };

    // The catch marker of a bomb at `hold`: 18 yd off, as near as can be to `before` (the last carrier's place, so a
    // line of two spots does not wander). nullopt: no floor for one.
    inline std::optional<Pad> CatchPad(Arena const& room, Floor const& floor, Vec2 hold,
        std::optional<Vec2> const& before)
    {
        std::optional<Pad> best;
        auto const tryAt = [&](Vec2 p, float extra)
        {
            float cost = PadCost(room, floor, p);
            if (cost >= kNoPad)
                return;
            cost += extra + (before ? std::min(DungeonKit::Distance(*before, p), 40.f) * 0.5f : 0.f);
            if (!best || cost < best->cost)
                best = Pad{ p, cost };
        };
        if (before)
        {
            float const yd = DungeonKit::Distance(*before, hold);
            if (yd >= Tune::kCatchYd - 1.f && yd <= Tune::kCatchYd + 1.5f)
                tryAt(*before, 0.f);
        }
        for (float const yd : { Tune::kCatchYd, Tune::kCatchYd + 3.f, Tune::kCatchYd + 7.f })
            for (std::uint32_t i = 0; i < 36; ++i)
                tryAt(DungeonKit::Advance(hold, DungeonKit::kTwoPi * float(i) / 36.f, yd),
                    (yd - Tune::kCatchYd) * 4.f);
        return best;
    }

    // Where a bot that did not catch its bomb takes it (the first one of a line): out of him and of the other lines,
    // a short walk, with room for a catch beside it. `reachYd`: as far as its fuse lets it run.
    inline std::optional<Pad> CarryPad(Arena const& room, Floor const& floor, Vec2 from, float reachYd)
    {
        std::vector<Pad> pads;
        auto const tryAt = [&](Vec2 p)
        {
            float const yd = DungeonKit::Distance(from, p);
            float const cost = yd <= reachYd ? PadCost(room, floor, p) : kNoPad;
            if (cost < kNoPad)
                pads.push_back({ p, cost + yd * 1.5f });
        };
        tryAt(from);
        for (float const yd : { 26.f, 30.f, 35.f, 41.f })
            for (std::uint32_t i = 0; i < 36; ++i)
                tryAt(DungeonKit::Advance(floor.boss, DungeonKit::kTwoPi * float(i) / 36.f, yd));
        std::sort(pads.begin(), pads.end(), [](Pad const& a, Pad const& b) { return a.cost < b.cost; });
        std::optional<Pad> best;
        std::size_t looked = 0;
        for (Pad const& p : pads)
        {
            if (best && (p.cost >= best->cost || ++looked > 40))
                break;
            std::optional<Pad> const next = CatchPad(room, floor, p.at, std::nullopt);
            float const cost = p.cost + (next ? next->cost : 500.f);
            if (!best || cost < best->cost)
                best = Pad{ p.at, cost };
        }
        return best;
    }

    enum class WaveMove : std::uint8_t
    {
        None,
        Catch,          // the catch marker alone
        Both,
    };

    // What a lava warning at `now` moves of a line. A carrier whose bomb explodes before the flood stays where it is;
    // whoever catches it has a whole fuse to stand there and must be on dry floor.
    inline WaveMove AfterWarning(Sector const& lava, std::uint32_t now, std::uint32_t due, Vec2 hold,
        std::optional<Vec2> const& pad)
    {
        if (due < now + Tune::kReplanUntilMs)
            return WaveMove::None;
        if (due > now + Tune::kWaveWarnMs && InSector(lava, hold, 1.f))
            return WaveMove::Both;
        return !pad || InSector(lava, *pad, 1.f) ? WaveMove::Catch : WaveMove::None;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The walk (HANDOFF 3.7: once, when Shazzrah is dead)
    // ----------------------------------------------------------------------------------------------------------------

    // The way down of his stock path 566550 (points 17, 2 to 7), then the place in Shazzrah's room: 10 yd north of the
    // Rune of Mazj.
    inline constexpr std::array<Point3, 8> kWalk{ {
        { 746.603f, -966.558f, -181.564f, 0.f },
        { 739.986f, -953.215f, -185.755f, 0.f },
        { 716.320f, -910.881f, -193.155f, 0.f },
        { 701.403f, -887.836f, -199.506f, 0.f },
        { 675.823f, -847.793f, -208.258f, 0.f },
        { 639.075f, -830.640f, -208.420f, 0.f },
        { 611.111f, -828.042f, -207.401f, 0.f },
        { 594.000f, -806.000f, -205.300f, 0.68f },
    } };
    inline constexpr Point3 kSettle = kWalk.back();

    inline float WalkYards(Vec2 from)
    {
        float yd = 0.f;
        for (Point3 const& p : kWalk)
        {
            yd += DungeonKit::Distance(from, p.XY());
            from = p.XY();
        }
        return yd;
    }

    // Whose room he fights in.
    constexpr std::uint32_t RoomSlot(bool walked)
    {
        return walked ? std::uint32_t(SLOT_SHAZZRAH) : std::uint32_t(SLOT_GEDDON);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The registry's budget (rule 7)
    // ----------------------------------------------------------------------------------------------------------------

    // `bombs` lines (the circle, the carrier's spot, the catch, the keep clear ring), `mistakes` at once, the hits that
    // live one update (an Explosion's two a bomb, a pulse), Inferno, Armageddon and the wave.
    constexpr std::uint32_t PeakMechanics(std::uint32_t bombs, std::uint32_t mistakes)
    {
        return bombs * 4 + mistakes + bombs * 2 + 1 + 3;
    }
}

#endif
