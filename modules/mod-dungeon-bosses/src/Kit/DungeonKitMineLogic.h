/*
 * mod-dungeon-bosses, the shared dungeon kit (Gnomeregan WP-KT-G, handoff section 3.11, F42; SP MT5): pure rules for
 * two-ring mines, a small ring that sets the mine off and a larger ring the blast hits. No engine headers;
 * host-tested by tests/kit_mines_test.cpp. The engine half is DungeonKitMines.h (TwoRingMines).
 *
 *   MineRings    the trigger and blast radii (blast >= trigger)
 *   InBlast      is a point inside a blast ring (2D radius, a height band)
 *   MineBook     the field's clocks: each mine's arm time and life, which are armed, which ran out, and which a
 *                detonator sets off (armed only, or every one)
 *   BlastHeat    the window in which the bots' blast rings are hot (a detonator's bar), for fields whose blast ring
 *                keeps the bots out only while it can go off (TwoRingMineSpec::blastHotOnDetonate)
 *   Maraudon KT-MAR (F80, section 7 #8 A): MineSpot, DigStep (one step toward a goal), DiggersWithin (who digs),
 *                ChainTargets (who a blast sets off), MineDwell (a trigger's grace per mine), MineDig (one dig's
 *                mines and clock), for TwoRingMines::Dig and MineField (DungeonKitMineField.h)
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_MINE_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_MINE_LOGIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace DungeonKit
{
    struct MineRings
    {
        float triggerYd = 3.f;      // a player inside for the grace sets it off (the registry's mine)
        float blastYd = 6.f;        // the blast hits every player inside (the script's hit)

        bool Valid() const { return triggerYd > 0.f && blastYd >= triggerYd; }
    };

    // Inside the blast: within `blastYd` on the map plane and `zBand` above or below the mine. Edges count.
    inline bool InBlast(Vec2 mine, float mineZ, Vec2 p, float pZ, float blastYd, float zBand)
    {
        return Distance(mine, p) <= blastYd + 1e-3f && std::fabs(pZ - mineZ) <= zBand;
    }

    // The clocks of a field of mines. Times are one clock's milliseconds (the owner's fight time).
    class MineBook
    {
    public:
        // lifeMs 0: until removed. A mine already in the book is replaced.
        void Add(std::uint32_t id, std::uint32_t nowMs, std::uint32_t armMs, std::uint32_t lifeMs)
        {
            Remove(id);
            _mines.push_back({ id, nowMs + armMs, lifeMs ? nowMs + lifeMs : 0 });
        }

        bool Remove(std::uint32_t id)
        {
            auto it = std::find_if(_mines.begin(), _mines.end(), [id](Mine const& m) { return m.id == id; });
            if (it == _mines.end())
                return false;
            _mines.erase(it);
            return true;
        }

        bool Has(std::uint32_t id) const
        {
            return std::any_of(_mines.begin(), _mines.end(), [id](Mine const& m) { return m.id == id; });
        }

        bool Armed(std::uint32_t id, std::uint32_t nowMs) const
        {
            for (Mine const& m : _mines)
                if (m.id == id)
                    return nowMs >= m.armAt;
            return false;
        }

        // The mines whose life has run out by `nowMs` (oldest first).
        std::vector<std::uint32_t> Expired(std::uint32_t nowMs) const
        {
            std::vector<std::uint32_t> out;
            for (Mine const& m : _mines)
                if (m.endAt && nowMs >= m.endAt)
                    out.push_back(m.id);
            return out;
        }

        // What a detonator sets off now: the armed mines, or every one (armedOnly false). Oldest first.
        std::vector<std::uint32_t> Detonations(std::uint32_t nowMs, bool armedOnly) const
        {
            std::vector<std::uint32_t> out;
            for (Mine const& m : _mines)
                if (!armedOnly || nowMs >= m.armAt)
                    out.push_back(m.id);
            return out;
        }

        std::vector<std::uint32_t> Ids() const
        {
            std::vector<std::uint32_t> out;
            out.reserve(_mines.size());
            for (Mine const& m : _mines)
                out.push_back(m.id);
            return out;
        }

        std::size_t ArmedCount(std::uint32_t nowMs) const
        {
            return static_cast<std::size_t>(std::count_if(_mines.begin(), _mines.end(),
                [nowMs](Mine const& m) { return nowMs >= m.armAt; }));
        }

        // The mine's arm time (none: no such mine, which no detonator covers).
        std::optional<std::uint32_t> ArmAt(std::uint32_t id) const
        {
            for (Mine const& m : _mines)
                if (m.id == id)
                    return m.armAt;
            return std::nullopt;
        }

        std::size_t Count() const { return _mines.size(); }
        void Clear() { _mines.clear(); }

    private:
        struct Mine
        {
            std::uint32_t id = 0;
            std::uint32_t armAt = 0;
            std::uint32_t endAt = 0;    // 0: no life
        };

        std::vector<Mine> _mines;
    };

    // GN2 A (Gnomeregan heroic pass 2): a blast ring that only a detonator can set off (a trip blows on the next tick,
    // too soon for a bot to step out) keeps the bots out only over the detonator's bar. Arm(now, bar, slack) opens
    // the window to now + bar + slack (the slack covers the land's tick); Stop closes it (a kick, or the land). A
    // mine is covered when it will be armed when the bar lands (armedOnly: the detonator sets off armed mines only).
    // A hot ring resolves at the land (its warning is LandLeftMs) and stays hot for RingHoldMs after it (RF7 I1: the
    // bots' view times it as the real blast, never later).
    class BlastHeat
    {
    public:
        struct RingTiming
        {
            std::uint32_t warnMs = 0;       // resolves at the land (0: the land has passed: no ring)
            std::uint32_t holdMs = 0;       // then stays (Persistent) this long, past the window's own end
        };

        void Arm(std::uint32_t nowMs, std::uint32_t barMs, std::uint32_t slackMs, bool armedOnly)
        {
            _landMs = nowMs + barMs;
            _untilMs = _landMs + slackMs;
            _armedOnly = armedOnly;
        }

        void Stop() { _untilMs = 0; }

        bool Live(std::uint32_t nowMs) const { return _untilMs && nowMs < _untilMs; }

        // Milliseconds of the window left (0: not live).
        std::uint32_t LeftMs(std::uint32_t nowMs) const { return Live(nowMs) ? _untilMs - nowMs : 0; }

        // Milliseconds until the bar lands (0: not live, or landed).
        std::uint32_t LandLeftMs(std::uint32_t nowMs) const
        {
            return Live(nowMs) && nowMs < _landMs ? _landMs - nowMs : 0;
        }

        // A hot ring registered now: hot from the land for twice the slack (the window ends one slack after it).
        RingTiming RingAt(std::uint32_t nowMs, std::uint32_t slackMs) const
        {
            std::uint32_t const warn = LandLeftMs(nowMs);
            return { warn, warn ? 2 * slackMs : 0 };
        }

        // An unknown mine (no arm time) is never covered.
        bool Covers(std::optional<std::uint32_t> armAtMs, std::uint32_t nowMs) const
        {
            return armAtMs && Live(nowMs) && (!_armedOnly || *armAtMs <= _landMs);
        }

    private:
        std::uint32_t _landMs = 0;
        std::uint32_t _untilMs = 0;
        bool _armedOnly = true;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Moving mines and the mine field's rules (Maraudon KT-MAR, F80: Gizlock heroic's Mine, Not Yours; HANDOFF section
    // 7 #8 A: the heroic field is one ZoneSet whose triggers the script polls, DungeonKitMineField.h)
    // ----------------------------------------------------------------------------------------------------------------

    // One mine as the field rules see it.
    struct MineSpot
    {
        std::uint32_t id = 0;
        Vec2 at;
        float z = 0.f;
        bool armed = false;
    };

    // One step of a digging mine toward `goal` at `speedYdPerSec` over `diffMs`, never closer than `stopYd` (it stops
    // there; already closer: it stays).
    inline Vec2 DigStep(Vec2 from, Vec2 goal, float speedYdPerSec, std::uint32_t diffMs, float stopYd = 0.f)
    {
        float const d = Distance(from, goal);
        float const room = d - std::max(0.f, stopYd);
        if (room <= 0.f || speedYdPerSec <= 0.f)
            return from;
        float const step = std::min(room, speedYdPerSec * float(diffMs) / 1000.f);
        return { from.x + (goal.x - from.x) / d * step, from.y + (goal.y - from.y) / d * step };
    }

    // The mines that start digging: within `withinYd` of `center` (2D; edges count) and `zBand` of its height, armed
    // ones only with `armedOnly`. In the spots' order.
    inline std::vector<std::uint32_t> DiggersWithin(std::vector<MineSpot> const& mines, Vec2 center, float centerZ,
        float withinYd, float zBand, bool armedOnly)
    {
        std::vector<std::uint32_t> out;
        for (MineSpot const& m : mines)
            if ((!armedOnly || m.armed) && Distance(m.at, center) <= withinYd + 1e-3f
                && std::fabs(m.z - centerZ) <= zBand)
                out.push_back(m.id);
        return out;
    }

    // Chain Reaction: the mines a blast at `center` sets off, within `chainYd` (2D; edges count) and `zBand`, armed
    // ones only with `armedOnly`; never `except` (the mine that blew). Nearest first, ties by the lower id.
    inline std::vector<std::uint32_t> ChainTargets(std::vector<MineSpot> const& mines, Vec2 center, float centerZ,
        float chainYd, float zBand, bool armedOnly, std::uint32_t except)
    {
        std::vector<std::pair<float, std::uint32_t>> hits;
        if (chainYd <= 0.f)
            return {};
        for (MineSpot const& m : mines)
        {
            if (m.id == except || (armedOnly && !m.armed) || std::fabs(m.z - centerZ) > zBand)
                continue;
            float const d = Distance(m.at, center);
            if (d <= chainYd + 1e-3f)
                hits.emplace_back(d, m.id);
        }
        std::sort(hits.begin(), hits.end());
        std::vector<std::uint32_t> out;
        out.reserve(hits.size());
        for (auto const& h : hits)
            out.push_back(h.second);
        return out;
    }

    // A trigger's grace per mine: someone inside the trigger ring for `graceMs` straight sets it off (grace 0: at
    // once). Leaving resets that mine's time.
    class MineDwell
    {
    public:
        // `inside`: a player is inside mine `id`'s trigger ring now. True: it goes off now.
        bool Step(std::uint32_t id, bool inside, std::uint32_t diffMs, std::uint32_t graceMs)
        {
            auto it = std::find_if(_in.begin(), _in.end(), [id](Entry const& e) { return e.id == id; });
            if (!inside)
            {
                if (it != _in.end())
                    _in.erase(it);
                return false;
            }
            if (it == _in.end())
            {
                _in.push_back({ id, 0 });
                it = std::prev(_in.end());
            }
            else
                it->ms += diffMs;
            return it->ms >= graceMs;
        }

        void Forget(std::uint32_t id)
        {
            _in.erase(std::remove_if(_in.begin(), _in.end(), [id](Entry const& e) { return e.id == id; }), _in.end());
        }

        void Clear() { _in.clear(); }
        std::size_t Count() const { return _in.size(); }

    private:
        struct Entry
        {
            std::uint32_t id = 0;
            std::uint32_t ms = 0;
        };

        std::vector<Entry> _in;
    };

    // One dig (Mine, Not Yours): the mines picked at its start walk toward the goal at `speed` for `durationMs` (0:
    // until Stop). Mines laid after the start never join it. Times are the field's own clock.
    class MineDig
    {
    public:
        void Begin(std::vector<std::uint32_t> ids, std::uint32_t nowMs, std::uint32_t durationMs, float speed,
            float stopYd = 0.f)
        {
            _ids = std::move(ids);
            _endMs = durationMs ? nowMs + durationMs : 0;
            _speed = speed;
            _stopYd = stopYd;
            _live = true;
        }

        // False once it ran out (it stops itself).
        bool Live(std::uint32_t nowMs)
        {
            if (_live && _endMs && nowMs >= _endMs)
                Stop();
            return _live;
        }

        bool Digging(std::uint32_t id) const
        {
            return _live && std::find(_ids.begin(), _ids.end(), id) != _ids.end();
        }

        void Drop(std::uint32_t id) { _ids.erase(std::remove(_ids.begin(), _ids.end(), id), _ids.end()); }
        void Stop() { _live = false; _ids.clear(); }

        std::vector<std::uint32_t> const& Ids() const { return _ids; }
        float Speed() const { return _speed; }
        float StopYd() const { return _stopYd; }

    private:
        std::vector<std::uint32_t> _ids;
        std::uint32_t _endMs = 0;
        float _speed = 0.f;
        float _stopYd = 0.f;
        bool _live = false;
    };
}

#endif
