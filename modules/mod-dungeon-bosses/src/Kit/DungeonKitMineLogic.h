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
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_MINE_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_MINE_LOGIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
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
}

#endif
