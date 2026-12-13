/*
 * Razorfen Downs, the climb's pure rules (KT-RFD, F66 and F67; FACTS-FRAMEWORK L100; the hard mode The Long Cold,
 * docs/dungeons/razorfen-downs-rework.md "Cast Down" and "Deepening Cold"). No engine headers; host-tested by
 * tests/razorfen_downs_climb_test.cpp. The engine half is RazorfenDownsKit::Climb (RazorfenDownsClimb.h).
 *
 * One climb: Begin (the yell) -> `warnMs` -> the cast-down (every player to the landing: Land) -> each climber gains a
 * stack `firstStackMs` after landing, then every `stackEveryMs`, until that climber reaches the arrival region (the
 * summit; its stacks cleared, no more stacks for it this climb) or dies or leaves. The owner is out of reach from the
 * landing until the first living player stands within `reachYd` of him (he resumes once per climb). The climb ends when
 * no landed climber is still climbing (every one arrived, died or left), or after `maxMs` (a safety; 0: none).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_CLIMB_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_CLIMB_LOGIC_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace RazorfenDownsKit
{
    struct ClimbTuning
    {
        std::uint32_t warnMs = 2000;        // the yell, then 2 s, then the cast-down
        std::uint32_t firstStackMs = 5000;  // Deepening Cold: the first stack 5 s after landing
        std::uint32_t stackEveryMs = 5000;  // ... then one every 5 s, no cap
        float reachYd = 15.f;               // the owner resumes when a living player is this close
        std::uint32_t maxMs = 0;            // a safety from the landing: the climb ends (0: none)
        std::uint32_t airborneRetryMs = 1500;   // a player in the air at the cast-down waits at most this long
    };

    enum class ClimbPhase : std::uint8_t
    {
        Idle,
        Warning,    // the yell is out; the cast-down comes at the end of warnMs
        Climbing,   // the group is on the ramp
    };

    // One climber, as the engine half sees it this tick.
    struct ClimberView
    {
        std::uint64_t guid = 0;
        bool present = true;    // alive, in the world, on the map
        bool arrived = false;   // inside the arrival region
    };

    struct ClimbReport
    {
        std::vector<std::uint64_t> stack;       // one stack each, now
        std::vector<std::uint64_t> arrived;     // reached the summit now (clear their stacks)
        std::vector<std::uint64_t> dropped;     // died or left now (clear their stacks)
        bool castDown = false;                  // the warning ran out now: teleport every player, then Land
        bool resumed = false;                   // the owner came back in reach now
        bool ended = false;                     // the climb ended now (every climber done, or the safety)
        bool timedOut = false;                  // ... by the safety
    };

    // The cast-down's mid-air guard (D6H request 2): a player who is falling or jumping at the cast-down is not
    // teleported mid-air (the client keeps the fall). It waits, checked every tick, and goes once it is on the ground,
    // or `retryMs` after the cast-down at the latest. The tracker lands every player at the cast-down, so the climb
    // never ends early while someone waits; the engine counts a waiting climber as present and not arrived.
    class CastDownQueue
    {
    public:
        // Every player to cast down; nobody goes yet (call Due).
        void Start(std::vector<std::uint64_t> const& guids, std::uint32_t retryMs)
        {
            _waiting = guids;
            _leftMs = retryMs;
        }

        // The players to teleport now: every waiting one not in `airborne`, or every waiting one once the retry ran
        // out. They leave the queue.
        std::vector<std::uint64_t> Due(std::uint32_t diff, std::vector<std::uint64_t> const& airborne)
        {
            _leftMs = _leftMs > diff ? _leftMs - diff : 0;
            std::vector<std::uint64_t> due;
            std::vector<std::uint64_t> keep;
            for (std::uint64_t g : _waiting)
            {
                bool const inAir = std::find(airborne.begin(), airborne.end(), g) != airborne.end();
                (inAir && _leftMs ? keep : due).push_back(g);
            }
            _waiting = std::move(keep);
            return due;
        }

        // A waiting player died or left: it never goes.
        void Drop(std::uint64_t guid)
        {
            _waiting.erase(std::remove(_waiting.begin(), _waiting.end(), guid), _waiting.end());
        }

        void Clear()
        {
            _waiting.clear();
            _leftMs = 0;
        }

        bool Waiting(std::uint64_t guid) const
        {
            return std::find(_waiting.begin(), _waiting.end(), guid) != _waiting.end();
        }

        bool Empty() const { return _waiting.empty(); }
        std::vector<std::uint64_t> const& List() const { return _waiting; }

    private:
        std::vector<std::uint64_t> _waiting;
        std::uint32_t _leftMs = 0;
    };

    class ClimbTracker
    {
    public:
        // Refused (false) while a climb runs.
        bool Begin(ClimbTuning tuning)
        {
            if (_phase != ClimbPhase::Idle)
                return false;
            _tuning = tuning;
            _phase = ClimbPhase::Warning;
            _leftMs = tuning.warnMs;
            _climbers.clear();
            _outOfReach = false;
            _climbMs = 0;
            return true;
        }

        // The cast-down happened: these players landed (their stack clocks start now; the owner is out of reach).
        void Land(std::vector<std::uint64_t> const& guids)
        {
            _phase = ClimbPhase::Climbing;
            _outOfReach = true;
            _climbMs = 0;
            _climbers.clear();
            for (std::uint64_t g : guids)
            {
                Climber c;
                c.guid = g;
                c.nextStackMs = _tuning.firstStackMs;
                _climbers.push_back(c);
            }
        }

        // Warning: counts down to the cast-down (report.castDown; the caller teleports and calls Land). Climbing:
        // stacks, arrivals, drops, the resume and the end. `view` lists the climbers (unknown guids are ignored; a
        // climber missing from `view` counts as gone). `anyoneInReach`: a living player within reachYd of the owner.
        ClimbReport Update(std::uint32_t diff, std::vector<ClimberView> const& view, bool anyoneInReach)
        {
            ClimbReport r;
            if (_phase == ClimbPhase::Warning)
            {
                if (_leftMs > diff)
                    _leftMs -= diff;
                else
                {
                    _leftMs = 0;
                    r.castDown = true;
                }
                return r;
            }
            if (_phase != ClimbPhase::Climbing)
                return r;
            _climbMs += diff;
            for (Climber& c : _climbers)
            {
                if (c.done)
                    continue;
                ClimberView const* v = Find(view, c.guid);
                if (!v || !v->present)
                {
                    c.done = true;
                    r.dropped.push_back(c.guid);
                    continue;
                }
                if (v->arrived)
                {
                    c.done = true;
                    c.arrived = true;
                    r.arrived.push_back(c.guid);
                    continue;
                }
                c.sinceLandMs += diff;
                while (_tuning.stackEveryMs && c.sinceLandMs >= c.nextStackMs)
                {
                    ++c.stacks;
                    r.stack.push_back(c.guid);
                    c.nextStackMs += _tuning.stackEveryMs;
                }
            }
            if (_outOfReach && anyoneInReach)
            {
                _outOfReach = false;
                r.resumed = true;
            }
            bool const allDone = std::all_of(_climbers.begin(), _climbers.end(),
                [](Climber const& c) { return c.done; });
            bool const safety = _tuning.maxMs && _climbMs >= _tuning.maxMs;
            if (allDone || safety)
            {
                r.ended = true;
                r.timedOut = !allDone;
                if (_outOfReach)
                {
                    _outOfReach = false;
                    r.resumed = true;
                }
                _phase = ClimbPhase::Idle;
            }
            return r;
        }

        // Every exit (a wipe, the boss's death, Stop).
        void Reset()
        {
            _phase = ClimbPhase::Idle;
            _climbers.clear();
            _outOfReach = false;
            _leftMs = 0;
            _climbMs = 0;
        }

        ClimbPhase Phase() const { return _phase; }
        bool Active() const { return _phase != ClimbPhase::Idle; }
        bool OutOfReach() const { return _outOfReach; }
        std::uint32_t ClimbMs() const { return _climbMs; }

        // Climbers still on the ramp (not arrived, not gone).
        std::vector<std::uint64_t> Climbing() const
        {
            std::vector<std::uint64_t> out;
            for (Climber const& c : _climbers)
                if (!c.done)
                    out.push_back(c.guid);
            return out;
        }

        std::vector<std::uint64_t> Landed() const
        {
            std::vector<std::uint64_t> out;
            for (Climber const& c : _climbers)
                out.push_back(c.guid);
            return out;
        }

        std::uint32_t Stacks(std::uint64_t guid) const
        {
            for (Climber const& c : _climbers)
                if (c.guid == guid)
                    return c.stacks;
            return 0;
        }

        std::uint32_t ArrivedCount() const
        {
            return static_cast<std::uint32_t>(std::count_if(_climbers.begin(), _climbers.end(),
                [](Climber const& c) { return c.arrived; }));
        }

    private:
        struct Climber
        {
            std::uint64_t guid = 0;
            std::uint32_t sinceLandMs = 0;
            std::uint32_t nextStackMs = 0;
            std::uint32_t stacks = 0;
            bool done = false;
            bool arrived = false;
        };

        static ClimberView const* Find(std::vector<ClimberView> const& view, std::uint64_t guid)
        {
            for (ClimberView const& v : view)
                if (v.guid == guid)
                    return &v;
            return nullptr;
        }

        ClimbTuning _tuning;
        ClimbPhase _phase = ClimbPhase::Idle;
        std::vector<Climber> _climbers;
        std::uint32_t _leftMs = 0;
        std::uint32_t _climbMs = 0;
        bool _outOfReach = false;
    };
}

#endif
