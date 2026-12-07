/*
 * mod-dungeon-bosses, the shared dungeon kit (Stormwind Stockade WP KT-S, HANDOFF section 3.11, F2, F44-F46): pure
 * rules for friendly NPCs that fight beside the group (the rescued Stockade guards). No engine headers; host-tested by
 * tests/kit_stockade_test.cpp. The engine half is DungeonKitGuards.h (GuardRoster).
 *
 *   GuardBook        who is a guard, his origin trio (the boss he was rescued from), Bound / Free / Dead, his duel
 *                    capacity (Hamhock's trio: two at once)
 *   GuardFaction     35 bound, 495 free (HANDOFF section 7 #10 A, rule 40)
 *   DuelBook         duels of a guard and one add each: the start time, the death timer (30 s), the oldest duel (the
 *                    bots' kill order, F46), the ring slot of a guard's second duel, ends by rioter death, guard death,
 *                    time out or cancel
 *   PickDuelGuard    which free guard takes a new rioter (rule 43): spare capacity, fewest duels, nearest, lowest key
 *   HitClock         whole seconds of the scripted per-second hit (TG5 45 / 625, HM3 190)
 *   GuardsHoldOff    the group is gone from the owner boss's fight: no scripted hit, no auto-engage (R-1-FW M-1)
 *
 * Keys are raw guids (ObjectGuid::GetRawValue); times are the caller's clock in ms.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_GUARD_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_GUARD_LOGIC_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace DungeonKit
{
    using GuardKey = std::uint64_t;

    std::uint8_t constexpr kNoTrio = 0xFF;          // a guard with no origin trio (the Whistle's guards, tests)
    std::uint8_t constexpr kAnyTrio = 0xFE;         // a query filter: every trio
    std::uint8_t constexpr kMaxDuelCapacity = 4;    // a guard holds at most this many duels at once (ring slots)
    std::uint32_t constexpr kDuelLengthMs = 30000;  // ruling 36: a guard dies after 30 s in the same duel

    enum class GuardState : std::uint8_t
    {
        Bound,      // a hostage: faction 35, not selectable, passive
        Free,       // fighting beside the group: faction 495, the named bosses drop his threat every tick (F2)
        Dead
    };

    // Rule 40, HANDOFF section 7 #10 A: bound hostages faction 35 (FACTION_FRIENDLY), freed and fighting guards 495
    // (FACTION_ESCORTEE_N_FRIEND_ACTIVE: friendly to both player factions, hostile to Defias 17).
    std::uint32_t constexpr kFactionBound = 35;
    std::uint32_t constexpr kFactionFree = 495;

    constexpr std::uint32_t GuardFaction(GuardState s)
    {
        return s == GuardState::Free ? kFactionFree : kFactionBound;
    }

    struct GuardRecord
    {
        GuardKey key = 0;
        std::uint8_t trio = kNoTrio;
        GuardState state = GuardState::Bound;
        std::uint8_t duelCapacity = 1;
    };

    class GuardBook
    {
    public:
        // False when the key is 0 or already in the book. Capacity is clamped to 1..kMaxDuelCapacity.
        bool Add(GuardKey key, std::uint8_t trio, GuardState state = GuardState::Bound, std::uint8_t duelCapacity = 1)
        {
            if (!key || Find(key))
                return false;
            _guards.push_back({ key, trio, state, ClampCapacity(duelCapacity) });
            return true;
        }

        GuardRecord const* Find(GuardKey key) const
        {
            for (GuardRecord const& g : _guards)
                if (g.key == key)
                    return &g;
            return nullptr;
        }

        // A dead guard stays dead (a new Add after Remove is the only way back: the instance respawns him).
        bool SetState(GuardKey key, GuardState state)
        {
            GuardRecord* g = Mutable(key);
            if (!g || g->state == GuardState::Dead || g->state == state)
                return false;
            g->state = state;
            return true;
        }

        bool SetCapacity(GuardKey key, std::uint8_t capacity)
        {
            GuardRecord* g = Mutable(key);
            if (!g)
                return false;
            g->duelCapacity = ClampCapacity(capacity);
            return true;
        }

        bool Remove(GuardKey key)
        {
            auto it = std::find_if(_guards.begin(), _guards.end(),
                [key](GuardRecord const& g) { return g.key == key; });
            if (it == _guards.end())
                return false;
            _guards.erase(it);
            return true;
        }

        // In the order they were added. `trio` kAnyTrio: every trio; `state` empty: every state.
        std::vector<GuardKey> Keys(std::uint8_t trio = kAnyTrio, std::optional<GuardState> state = {}) const
        {
            std::vector<GuardKey> out;
            for (GuardRecord const& g : _guards)
                if ((trio == kAnyTrio || g.trio == trio) && (!state || g.state == *state))
                    out.push_back(g.key);
            return out;
        }

        std::size_t Count(std::uint8_t trio = kAnyTrio, std::optional<GuardState> state = {}) const
        {
            return Keys(trio, state).size();
        }

        std::vector<GuardRecord> const& All() const { return _guards; }
        std::size_t Size() const { return _guards.size(); }
        void Clear() { _guards.clear(); }

    private:
        static std::uint8_t ClampCapacity(std::uint8_t c)
        {
            return std::clamp<std::uint8_t>(c, 1, kMaxDuelCapacity);
        }

        GuardRecord* Mutable(GuardKey key)
        {
            for (GuardRecord& g : _guards)
                if (g.key == key)
                    return &g;
            return nullptr;
        }

        std::vector<GuardRecord> _guards;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Duels (F44-F46)
    // ----------------------------------------------------------------------------------------------------------------

    enum class DuelEnd : std::uint8_t
    {
        RioterDied,     // a player (or anything) killed the rioter: the guard is free again
        GuardDied,      // the guard died some other way (a trick, Marzon, a mark): the rioter is loose
        TimedOut,       // the death timer ran out: the guard dies (the roster kills him)
        Canceled        // the script ended it (EndDuel, Clear)
    };

    struct Duel
    {
        std::uint32_t id = 0;
        GuardKey guard = 0;
        GuardKey rioter = 0;
        std::uint64_t startMs = 0;
        std::uint8_t slot = 0;      // the guard's ring slot (0 first duel, 1 his second: Hamhock's trio)
    };

    class DuelBook
    {
    public:
        explicit DuelBook(std::uint32_t lengthMs = kDuelLengthMs) : _lengthMs(lengthMs ? lengthMs : kDuelLengthMs) { }

        // Returns the duel id, 0 when refused: a key 0, the guard at `capacity`, or the rioter already in a duel.
        std::uint32_t Start(GuardKey guard, GuardKey rioter, std::uint64_t nowMs, std::uint8_t capacity = 1)
        {
            if (!guard || !rioter || guard == rioter || ByRioter(rioter))
                return 0;
            std::optional<std::uint8_t> const slot = FreeSlot(guard, capacity);
            if (!slot)
                return 0;
            Duel d{ _nextId++, guard, rioter, nowMs, *slot };
            _duels.push_back(d);
            return d.id;
        }

        // The lowest ring slot the guard has free under `capacity` (empty: at capacity).
        std::optional<std::uint8_t> FreeSlot(GuardKey guard, std::uint8_t capacity) const
        {
            capacity = std::clamp<std::uint8_t>(capacity, 1, kMaxDuelCapacity);
            for (std::uint8_t s = 0; s < capacity; ++s)
            {
                bool taken = false;
                for (Duel const& d : _duels)
                    if (d.guard == guard && d.slot == s)
                        taken = true;
                if (!taken)
                    return s;
            }
            return std::nullopt;
        }

        std::size_t DuelsOf(GuardKey guard) const
        {
            return static_cast<std::size_t>(
                std::count_if(_duels.begin(), _duels.end(), [guard](Duel const& d) { return d.guard == guard; }));
        }

        bool Dueling(GuardKey guard) const { return DuelsOf(guard) > 0; }

        Duel const* ByRioter(GuardKey rioter) const
        {
            for (Duel const& d : _duels)
                if (d.rioter == rioter)
                    return &d;
            return nullptr;
        }

        Duel const* ById(std::uint32_t id) const
        {
            for (Duel const& d : _duels)
                if (d.id == id)
                    return &d;
            return nullptr;
        }

        // The guard's duels, oldest first.
        std::vector<Duel> Of(GuardKey guard) const
        {
            std::vector<Duel> out;
            for (Duel const& d : _duels)
                if (d.guard == guard)
                    out.push_back(d);
            return out;
        }

        // Removes and returns the rioter's duel (empty: none).
        std::optional<Duel> EndByRioter(GuardKey rioter)
        {
            auto it = std::find_if(_duels.begin(), _duels.end(),
                [rioter](Duel const& d) { return d.rioter == rioter; });
            if (it == _duels.end())
                return std::nullopt;
            Duel const d = *it;
            _duels.erase(it);
            return d;
        }

        // Removes and returns every duel of the guard, oldest first.
        std::vector<Duel> EndByGuard(GuardKey guard)
        {
            std::vector<Duel> out = Of(guard);
            std::erase_if(_duels, [guard](Duel const& d) { return d.guard == guard; });
            return out;
        }

        // Removes and returns the duels whose timer ran out at `nowMs` (at least the length since the start), oldest
        // first. A guard who times out dies, so the caller ends his other duels with EndByGuard (GuardDied).
        std::vector<Duel> Expired(std::uint64_t nowMs)
        {
            std::vector<Duel> out;
            for (Duel const& d : _duels)
                if (nowMs >= d.startMs + _lengthMs)
                    out.push_back(d);
            std::erase_if(_duels, [this, nowMs](Duel const& d) { return nowMs >= d.startMs + _lengthMs; });
            return out;
        }

        // The oldest live duel (the earliest start; equal starts: the one started first). F46: its rioter is the bots'
        // kill target.
        std::optional<Duel> Oldest() const
        {
            Duel const* best = nullptr;
            for (Duel const& d : _duels)
                if (!best || d.startMs < best->startMs)
                    best = &d;
            if (!best)
                return std::nullopt;
            return *best;
        }

        GuardKey OldestRioter() const
        {
            std::optional<Duel> const d = Oldest();
            return d ? d->rioter : 0;
        }

        // Time left on a duel's death timer (0 when over or unknown).
        std::uint32_t LeftMs(std::uint32_t id, std::uint64_t nowMs) const
        {
            Duel const* d = ById(id);
            if (!d || nowMs >= d->startMs + _lengthMs)
                return 0;
            return static_cast<std::uint32_t>(d->startMs + _lengthMs - nowMs);
        }

        std::uint32_t LengthMs() const { return _lengthMs; }
        std::vector<Duel> const& All() const { return _duels; }
        std::size_t Size() const { return _duels.size(); }
        void Clear() { _duels.clear(); }

    private:
        std::uint32_t _lengthMs;
        std::uint32_t _nextId = 1;
        std::vector<Duel> _duels;
    };

    // A free guard who could take a new rioter: his duel capacity and his distance to the rioter.
    struct DuelCandidate
    {
        GuardKey key = 0;
        std::uint8_t capacity = 1;
        float distYd = 0.f;
    };

    // Rule 43 (a set of equal targets the group must split gets a script assignment): the candidate with spare
    // capacity, the fewest live duels first (one rioter per guard before anyone takes a second), then the nearest, then
    // the lowest key. 0: nobody has room.
    inline GuardKey PickDuelGuard(std::span<DuelCandidate const> candidates, DuelBook const& book)
    {
        DuelCandidate const* best = nullptr;
        std::size_t bestDuels = 0;
        for (DuelCandidate const& c : candidates)
        {
            if (!c.key || !book.FreeSlot(c.key, c.capacity))
                continue;
            std::size_t const duels = book.DuelsOf(c.key);
            bool better = !best;
            if (best)
            {
                if (duels != bestDuels)
                    better = duels < bestDuels;
                else if (c.distYd != best->distYd)
                    better = c.distYd < best->distYd;
                else
                    better = c.key < best->key;
            }
            if (better)
            {
                best = &c;
                bestDuels = duels;
            }
        }
        return best ? best->key : 0;
    }

    // R-1-FW M-1 (also R-1-BZ M2): the freed guards fight for the group, never instead of it. With holdWithoutPlayers
    // on, while the roster's owner is a named (shielded) boss and no living player or player-controlled unit is on
    // his threat list (a wipe, or the whole group feigned or vanished), the guards neither land the scripted hit nor
    // auto-engage a boss; their duels go on. The owner's arena guard evades him (ArenaGuardOptions::evadeNoPlayersMs,
    // the Stockade leash's 2 s).
    constexpr bool GuardsHoldOff(bool holdWithoutPlayers, bool ownerShielded, bool ownerHasPlayerSide)
    {
        return holdWithoutPlayers && ownerShielded && !ownerHasPlayerSide;
    }

    // Whole periods of a scripted per-period hit (the guards' 190 per s): Advance returns how many fell due.
    class HitClock
    {
    public:
        explicit HitClock(std::uint32_t periodMs = 1000) : _periodMs(periodMs ? periodMs : 1000) { }

        std::uint32_t Advance(std::uint32_t diffMs)
        {
            _accMs += diffMs;
            std::uint32_t const due = _accMs / _periodMs;
            _accMs %= _periodMs;
            return due;
        }

        void Reset() { _accMs = 0; }
        std::uint32_t PeriodMs() const { return _periodMs; }

    private:
        std::uint32_t _periodMs;
        std::uint32_t _accMs = 0;
    };
}

#endif
