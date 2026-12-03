/*
 * mod-dungeon-bosses, the shared dungeon kit (Zul'Gurub WP KT-R, HANDOFF section 3.2.1): the pure rules of the
 * instanced raid boss frame and its helpers. No engine header, so host tests include it as is
 * (tests/kit_raid_test.cpp). The engine parts are DungeonKitRaid.{h,cpp} (the frame, the test knobs), DungeonKitLoot
 * (AddLoot, LootChest), DungeonKitSpirit.{h,cpp} (spirit form) and DungeonKitRaidUnits.{h,cpp} (the moving vehicle,
 * seen only near, the power-bar meter).
 *
 *   CountMapHeads     the raid count (section 7 #6 A): non-GM players on the instance map at the pull, alive or dead,
 *                     bots in (they are players), spectators out
 *   ScaledPerPlayer   health per player at a test scale (1..100 %)
 *   TestKnobs         `.dbtest <x> health <pct>` and `count <n>`: armed per instance for the next pull only, lapsing
 *                     after 10 min unused (LS Z1)
 *   FightBook         per instance: the open raid fights, the armed knobs (refused while a fight runs), the live
 *                     fight's facts for adds and helpers
 *   Draw, PickDraw    a loot draw: Distinct (min(count, list) distinct items) or Repeat (count draws with repeats)
 *   ChestRows         rows per chest when a chest's loot passes the engine's 18-row cap (a second chest beside it)
 *   FightEnd          why a fight ended (the evade line's reason)
 *   SpiritBook        spirit form: who is a ghost, the raise budget (a catch only while a target is free for it)
 *   CarryPath         a moving vehicle's legs (MovePoint ids, the next leg, the length)
 *   RevealLatch       a unit seen only near a viewer: shown within a radius, hidden again after a grace (or latched)
 *   MeterTrack        a meter on a power bar: 0..max, wrap or clamp at max, thresholds crossed once per fill
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_LOGIC_H

#include "DungeonKitLoot.h"
#include "DungeonKitRaidCount.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace DungeonKit::Raid
{
    using Key = std::uint64_t;

    // ----------------------------------------------------------------------------------------------------------------
    // The raid count (section 7 #6 A)
    // ----------------------------------------------------------------------------------------------------------------

    // One player on the instance map at the pull.
    struct MapHead
    {
        bool gameMaster = false;    // a GM in GM mode: never counted
        bool spectator = false;     // an arena spectator: never counted
        bool alive = true;          // read only by tests: the dead count too (Open Ruling 31)
    };

    // The players who count: every non-GM, non-spectator player on the map, alive or dead, bots in. Read once at the
    // pull and held for the fight (a raid instance refuses entry during an encounter, so the count cannot grow).
    inline std::uint32_t CountMapHeads(std::vector<MapHead> const& heads)
    {
        std::uint32_t n = 0;
        for (MapHead const& h : heads)
            if (!h.gameMaster && !h.spectator)
                ++n;
        return n;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Test knobs (section 7 #11 A; Z1, RB-49)
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t kMinTestHealthPct = 1;
    constexpr std::uint32_t kMaxTestHealthPct = 100;
    constexpr std::uint32_t kMaxTestCount = 80;         // a count override above 40 tests the unclamped loot count
    // Armed knobs no pull took within this long lapse (LS Z1: a knob a GM left armed never reaches a real raid's pull).
    constexpr std::uint64_t kKnobLifeMs = 10 * 60 * 1000;

    // perPlayer x pct / 100, rounded, at least 1 (0 stays 0: no health change).
    constexpr std::uint32_t ScaledPerPlayer(std::uint32_t perPlayer, std::uint32_t pct)
    {
        if (!perPlayer)
            return 0;
        std::uint64_t const v = (std::uint64_t(perPlayer) * pct + 50) / 100;
        return v < 1 ? 1 : static_cast<std::uint32_t>(v);
    }

    struct TestKnobs
    {
        std::uint32_t healthPct = 100;  // 100: no scale
        std::uint32_t count = 0;        // 0: the map read; else the held count is exactly this (a test override)

        static constexpr bool ValidPct(std::uint32_t pct)
        {
            return pct >= kMinTestHealthPct && pct <= kMaxTestHealthPct;
        }
        static constexpr bool ValidCount(std::uint32_t n) { return n <= kMaxTestCount; }
        bool Scaled() const { return healthPct != 100; }
        bool Any() const { return Scaled() || count != 0; }
        void Clear() { *this = TestKnobs{}; }
    };

    enum class ArmResult : std::uint8_t
    {
        Armed,          // set for the next pull
        Cleared,        // the knob was set to its "off" value (health 100, count 0)
        Invalid,        // out of range
        FightOpen,      // refused: a raid boss fight runs in this instance
    };

    inline char const* ArmResultName(ArmResult r)
    {
        switch (r)
        {
            case ArmResult::Armed: return "armed";
            case ArmResult::Cleared: return "cleared";
            case ArmResult::Invalid: return "invalid";
            case ArmResult::FightOpen: return "refused (a fight is running)";
        }
        return "?";
    }

    // What adds and helpers may read about the live fight of an instance (FightBook::Live).
    struct LiveFight
    {
        Key boss = 0;                   // the boss's raw guid
        std::uint32_t entry = 0;
        std::string bossKey;
        std::uint32_t held = 0;         // the held count (unclamped)
        std::uint32_t healthPct = 100;  // the test scale in force (adds follow it)
        bool heroic = false;
        bool hardMode = false;
        std::uint64_t startMs = 0;
    };

    // Per instance (key = map id << 32 | instance id): the open raid fights and the armed test knobs. Not thread-safe
    // by itself: the engine wraps it in a mutex (instance maps update on different threads).
    class FightBook
    {
    public:
        // A fight opened. True when it replaced a stale record of the same boss.
        bool Open(Key instance, LiveFight const& fight)
        {
            auto& fights = _open[instance];
            bool const replaced = fights.erase(fight.boss) != 0;
            fights.emplace(fight.boss, fight);
            return replaced;
        }

        // The fight of `boss` closed. True when it was open.
        bool Close(Key instance, Key boss)
        {
            auto it = _open.find(instance);
            if (it == _open.end())
                return false;
            bool const was = it->second.erase(boss) != 0;
            if (it->second.empty())
                _open.erase(it);
            return was;
        }

        bool AnyOpen(Key instance) const
        {
            auto it = _open.find(instance);
            return it != _open.end() && !it->second.empty();
        }

        std::size_t OpenCount(Key instance) const
        {
            auto it = _open.find(instance);
            return it == _open.end() ? 0 : it->second.size();
        }

        // The live fight of the instance (the first open one; a raid runs one at a time).
        std::optional<LiveFight> Live(Key instance) const
        {
            auto it = _open.find(instance);
            if (it == _open.end() || it->second.empty())
                return std::nullopt;
            return it->second.begin()->second;
        }

        std::vector<LiveFight> AllLive() const
        {
            std::vector<LiveFight> out;
            for (auto const& [instance, fights] : _open)
                for (auto const& [boss, fight] : fights)
                    out.push_back(fight);
            return out;
        }

        // `.dbtest <x> health <pct>` at `nowMs`: 100 clears it. Refused while a fight runs in the instance. Arming
        // (either knob) restarts the life of both.
        ArmResult ArmHealth(Key instance, std::uint32_t pct, std::uint64_t nowMs)
        {
            if (!TestKnobs::ValidPct(pct))
                return ArmResult::Invalid;
            if (AnyOpen(instance))
                return ArmResult::FightOpen;
            Lapse(instance, nowMs);
            ArmedKnobs& k = _armed[instance];
            k.knobs.healthPct = pct;
            k.atMs = nowMs;
            return Settle(instance, pct == 100);
        }

        // `.dbtest <x> count <n>` at `nowMs`: 0 clears it. Refused while a fight runs in the instance.
        ArmResult ArmCount(Key instance, std::uint32_t n, std::uint64_t nowMs)
        {
            if (!TestKnobs::ValidCount(n))
                return ArmResult::Invalid;
            if (AnyOpen(instance))
                return ArmResult::FightOpen;
            Lapse(instance, nowMs);
            ArmedKnobs& k = _armed[instance];
            k.knobs.count = n;
            k.atMs = nowMs;
            return Settle(instance, n == 0);
        }

        // The knobs armed for the next pull at `nowMs` (none once lapsed; no change).
        TestKnobs Armed(Key instance, std::uint64_t nowMs) const
        {
            auto it = _armed.find(instance);
            if (it == _armed.end() || Stale(it->second, nowMs))
                return TestKnobs{};
            return it->second.knobs;
        }

        // Milliseconds before the armed knobs lapse (0: none armed).
        std::uint64_t LifeLeftMs(Key instance, std::uint64_t nowMs) const
        {
            auto it = _armed.find(instance);
            if (it == _armed.end() || Stale(it->second, nowMs))
                return 0;
            return it->second.atMs + kKnobLifeMs - nowMs;
        }

        // The pull at `nowMs` takes the armed knobs: they apply to this fight only. Lapsed knobs are dropped, and
        // `lapsed` (when given) says so.
        TestKnobs Take(Key instance, std::uint64_t nowMs, bool* lapsed = nullptr)
        {
            if (lapsed)
                *lapsed = false;
            auto it = _armed.find(instance);
            if (it == _armed.end())
                return TestKnobs{};
            bool const stale = Stale(it->second, nowMs);
            TestKnobs const k = stale ? TestKnobs{} : it->second.knobs;
            _armed.erase(it);
            if (lapsed)
                *lapsed = stale;
            return k;
        }

        // Forget everything of an instance (the map unloads, `.dbtest <x> health 100` + `count 0` alike).
        void Forget(Key instance)
        {
            _armed.erase(instance);
            _open.erase(instance);
        }

        bool Empty() const { return _open.empty() && _armed.empty(); }

    private:
        struct ArmedKnobs
        {
            TestKnobs knobs;
            std::uint64_t atMs = 0;
        };

        static bool Stale(ArmedKnobs const& k, std::uint64_t nowMs) { return nowMs >= k.atMs + kKnobLifeMs; }

        // A lapsed entry goes before a new knob joins it (a fresh arm never revives an old one).
        void Lapse(Key instance, std::uint64_t nowMs)
        {
            auto it = _armed.find(instance);
            if (it != _armed.end() && Stale(it->second, nowMs))
                _armed.erase(it);
        }

        ArmResult Settle(Key instance, bool cleared)
        {
            auto it = _armed.find(instance);
            if (it != _armed.end() && !it->second.knobs.Any())
                _armed.erase(it);
            return cleared ? ArmResult::Cleared : ArmResult::Armed;
        }

        std::map<Key, std::map<Key, LiveFight>> _open;
        std::map<Key, ArmedKnobs> _armed;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Loot draws (section 7 #7 A)
    // ----------------------------------------------------------------------------------------------------------------

    // Draw, DrawName, PickDraw, kLootRowCap and ChestRows live in DungeonKitLoot.h (AddLoot and LootChest use them).
    using DungeonKit::ChestRows;
    using DungeonKit::Draw;
    using DungeonKit::DrawName;
    using DungeonKit::kLootRowCap;
    using DungeonKit::PickDraw;

    // ----------------------------------------------------------------------------------------------------------------
    // Why a fight ended
    // ----------------------------------------------------------------------------------------------------------------

    enum class FightEnd : std::uint8_t
    {
        Reset,      // Reset() with a fight still open
        Evade,      // an evade with a living player left (a boundary, a script)
        Wipe,       // no living non-GM player on the map at the evade
        Gm,         // a GM ended it (`.dbtest`)
        Kill,       // JustDied
        Despawn,    // the AI went away with the fight open
    };

    inline char const* FightEndName(FightEnd end)
    {
        switch (end)
        {
            case FightEnd::Reset: return "reset";
            case FightEnd::Evade: return "evade";
            case FightEnd::Wipe: return "wipe";
            case FightEnd::Gm: return "gm";
            case FightEnd::Kill: return "kill";
            case FightEnd::Despawn: return "despawn";
        }
        return "?";
    }

    inline FightEnd EvadeReasonFor(bool gm, bool anyLivingPlayer)
    {
        if (gm)
            return FightEnd::Gm;
        return anyLivingPlayer ? FightEnd::Evade : FightEnd::Wipe;
    }

    // The health percent with one decimal for cycle lines (LS Z62): "hp=63.4".
    inline std::string HealthPctText(std::uint64_t health, std::uint64_t maxHealth)
    {
        if (!maxHealth)
            return "hp=0.0";
        std::uint64_t const tenths = (health * 1000 + maxHealth / 2) / maxHealth;
        return "hp=" + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spirit form (F17; Mandokir's heroic spirit run, SPEC MK14)
    // ----------------------------------------------------------------------------------------------------------------

    enum class CatchResult : std::uint8_t
    {
        Caught,         // a new ghost: clamp the hit, apply the ghost state
        AlreadyGhost,   // a ghost takes no hit
        NoTarget,       // no free target (every spirit spent or reserved by a running ghost): a death is a death
        Disarmed,       // the catcher is off
    };

    // Who is a ghost and how many raises remain. A catch reserves one free target: it is allowed only while the
    // targets left (not spent) outnumber the ghosts running, so every ghost has a spirit to reach.
    class SpiritBook
    {
    public:
        void Arm(std::uint32_t targets)
        {
            _armed = true;
            _targets = targets;
        }

        // Off: the ghosts to restore (alive, the ghost state removed), then an empty book.
        std::vector<Key> Disarm()
        {
            std::vector<Key> out;
            for (auto const& [player, since] : _ghosts)
                out.push_back(player);
            _ghosts.clear();
            _armed = false;
            _targets = 0;
            return out;
        }

        bool Armed() const { return _armed; }

        // The boss changed the target count (a spirit died, a new one stands).
        void SetTargets(std::uint32_t targets) { _targets = targets; }
        std::uint32_t Targets() const { return _targets; }
        std::uint32_t Free() const
        {
            return _targets > _ghosts.size() ? _targets - static_cast<std::uint32_t>(_ghosts.size()) : 0;
        }

        bool IsGhost(Key player) const { return _ghosts.count(player) != 0; }
        std::size_t Ghosts() const { return _ghosts.size(); }

        // A lethal hit on `player` at `nowMs`.
        CatchResult Catch(Key player, std::uint64_t nowMs)
        {
            if (!_armed)
                return CatchResult::Disarmed;
            if (IsGhost(player))
                return CatchResult::AlreadyGhost;
            if (!Free())
                return CatchResult::NoTarget;
            _ghosts.emplace(player, nowMs);
            return CatchResult::Caught;
        }

        // The ghost reached a target: it is spent. False when `player` was no ghost.
        bool Raise(Key player)
        {
            if (!_ghosts.erase(player))
                return false;
            if (_targets)
                --_targets;
            return true;
        }

        // The ghost left (logged out, left the map, ran out of time): the reservation is freed, no target spent.
        bool Drop(Key player) { return _ghosts.erase(player) != 0; }

        // Ghosts running longer than `maxMs` (0: never) at `nowMs`.
        std::vector<Key> Overdue(std::uint64_t nowMs, std::uint64_t maxMs) const
        {
            std::vector<Key> out;
            if (!maxMs)
                return out;
            for (auto const& [player, since] : _ghosts)
                if (nowMs >= since + maxMs)
                    out.push_back(player);
            return out;
        }

        std::vector<Key> GhostList() const
        {
            std::vector<Key> out;
            for (auto const& [player, since] : _ghosts)
                out.push_back(player);
            return out;
        }

    private:
        bool _armed = false;
        std::uint32_t _targets = 0;
        std::map<Key, std::uint64_t> _ghosts;     // ghost -> caught at (ms)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Moving vehicle (F29; Mar'li's cocoons, Hakkar's Shadra aspect)
    // ----------------------------------------------------------------------------------------------------------------

    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
    };

    // The legs of a carry: MovePoint ids kBasePointId + leg index, one leg at a time.
    class CarryPath
    {
    public:
        static constexpr std::uint32_t kBasePointId = 0x4B430000;     // "KC" + leg

        void Set(std::vector<Point3> legs)
        {
            _legs = std::move(legs);
            _next = 0;
        }

        void Clear()
        {
            _legs.clear();
            _next = 0;
        }

        bool Empty() const { return _legs.empty(); }
        bool Done() const { return _next >= _legs.size(); }
        std::size_t NextIndex() const { return _next; }
        std::size_t Legs() const { return _legs.size(); }
        std::optional<Point3> Next() const
        {
            if (Done())
                return std::nullopt;
            return _legs[_next];
        }
        std::uint32_t NextPointId() const { return kBasePointId + static_cast<std::uint32_t>(_next); }

        // A MovementInform point id arrived. True when it was the current leg (the path moves on).
        bool Arrived(std::uint32_t pointId)
        {
            if (Done() || pointId != NextPointId())
                return false;
            ++_next;
            return true;
        }

        // The 2D length from `from` through every leg not walked yet.
        float RemainingYd(Point3 from) const
        {
            float total = 0.f;
            Point3 at = from;
            for (std::size_t i = _next; i < _legs.size(); ++i)
            {
                total += std::hypot(_legs[i].x - at.x, _legs[i].y - at.y);
                at = _legs[i];
            }
            return total;
        }

    private:
        std::vector<Point3> _legs;
        std::size_t _next = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Seen only near (F19; Arlokk's prowlers and clones, Jin'do's Shades)
    // ----------------------------------------------------------------------------------------------------------------

    struct RevealRule
    {
        float radiusYd = 3.f;           // a viewer this close (3D) shows the unit
        std::uint32_t hideAfterMs = 0;  // hidden again this long after the last viewer left (0: at once)
        bool latch = false;             // once shown, shown for good (found)
    };

    // One hidden unit's state. Update with whether a viewer is in range now and the time since the last update.
    class RevealLatch
    {
    public:
        enum class Step : std::uint8_t { None, Shown, Hidden };

        Step Update(bool viewerInRange, std::uint32_t diffMs, RevealRule const& rule)
        {
            if (viewerInRange)
            {
                _awayMs = 0;
                if (_shown)
                    return Step::None;
                _shown = true;
                return Step::Shown;
            }
            if (!_shown || rule.latch)
                return Step::None;
            _awayMs += diffMs;
            if (_awayMs < rule.hideAfterMs)
                return Step::None;
            _shown = false;
            _awayMs = 0;
            return Step::Hidden;
        }

        bool Shown() const { return _shown; }

        // Forced (a gong's reveal, the script): shown or hidden now, the grace cleared.
        void Force(bool shown)
        {
            _shown = shown;
            _awayMs = 0;
        }

    private:
        bool _shown = false;
        std::uint32_t _awayMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Power-bar meter (F31; Mandokir's experience, Bethekk's Gaze)
    // ----------------------------------------------------------------------------------------------------------------

    struct MeterStep
    {
        std::uint32_t value = 0;                // after the change
        std::uint32_t fills = 0;                // times it reached max (wrap: each fill carries over; clamp: 0 or 1)
        std::vector<std::uint32_t> crossed;     // thresholds crossed upward, in order (once per fill)
    };

    // 0..max. With `wrap` a fill carries the rest over (100 a level: 230 is two levels and 30); without, it stops at
    // max and reports one fill the first time it gets there. Thresholds (e.g. 75) are reported when crossed upward.
    class MeterTrack
    {
    public:
        MeterTrack(std::uint32_t max = 100, bool wrap = false, std::vector<std::uint32_t> thresholds = {})
            : _max(std::max<std::uint32_t>(max, 1)), _wrap(wrap), _thresholds(std::move(thresholds))
        {
            std::sort(_thresholds.begin(), _thresholds.end());
        }

        MeterStep Add(std::int64_t delta)
        {
            MeterStep step;
            if (delta <= 0)
            {
                std::int64_t const v = std::int64_t(_value) + delta;
                _value = v < 0 ? 0 : static_cast<std::uint32_t>(v);
                step.value = _value;
                return step;
            }
            std::uint64_t left = static_cast<std::uint64_t>(delta);
            while (left)
            {
                if (!_wrap && _value >= _max)
                    break;
                std::uint32_t const before = _value;
                std::uint64_t const room = _max - _value;
                std::uint32_t const take = static_cast<std::uint32_t>(std::min<std::uint64_t>(left, room));
                _value += take;
                left -= take;
                for (std::uint32_t t : _thresholds)
                    if (t > before && t <= _value && t < _max)
                        step.crossed.push_back(t);
                if (_value >= _max)
                {
                    ++step.fills;
                    if (_wrap)
                        _value = 0;
                }
            }
            step.value = _value;
            return step;
        }

        void Set(std::uint32_t value) { _value = std::min(value, _wrap ? _max - 1 : _max); }
        void Reset() { _value = 0; }
        std::uint32_t Value() const { return _value; }
        std::uint32_t Max() const { return _max; }
        bool Wraps() const { return _wrap; }

    private:
        std::uint32_t _max;
        bool _wrap;
        std::vector<std::uint32_t> _thresholds;
        std::uint32_t _value = 0;
    };
}

#endif
