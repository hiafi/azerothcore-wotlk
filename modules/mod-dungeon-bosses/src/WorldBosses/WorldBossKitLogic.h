/*
 * mod-dungeon-bosses, T1 world bosses: the open-world framework's pure rules (HANDOFF section 3.2; no engine headers,
 * host-tested by tests/world_bosses_test.cpp). The engine glue that uses them is WorldBossKit.{h,cpp}.
 *
 *   LockoutBook      the graveyard lockout of one fight (section 3.2 item 6, rulings 6, 21, 22, 28, 37, section 7
 *                    #4 A): players seen on the threat list, died in the fight, marked on release, hit by the effect.
 *                    Keyed on release, never on death; a battle resurrection before release escapes; the fight's end
 *                    returns its marks and effects to strip.
 *   FightTable       the live-fight registry (section 3.2 item 2, F2): one record per (map, boss guid) with the pull
 *                    anchor, the lockout spell pair and the book; the player hooks reach a fight only through it; a
 *                    record whose boss is gone is pruned on the next look at its map. Not thread-safe by itself: the
 *                    engine wraps it in a mutex (maps 0 and 1 update on different threads).
 *   FightEnd         why a fight ended (the evade line's reason: leash, wipe, gm; kill; reset; despawn)
 *   TestKnobs        the test-only health scale and count floor (section 7 #14 A): armed by `.wbtest` or SIM-K, taken
 *                    by the next pull, cleared when that fight ends (section 3.5 rule 4)
 *   PullLatch        the pull point: latched once per fight, cleared at its end
 *   Ground rule      section 3.2.5 (section 7 #18 A, no arena guard): a ring spot at a bearing, or a random spot in an
 *                    annulus, accepted only on the boss's walkable ground: a floor within maxDz of his, no drop
 *                    within edgeYd, reachable by path; bearings step 45 degrees out from the asked one
 *
 * Keys are raw guid values (ObjectGuid::GetRawValue()), so the tests run without the engine.
 */

#ifndef MOD_DUNGEON_BOSSES_WORLD_BOSS_KIT_LOGIC_H
#define MOD_DUNGEON_BOSSES_WORLD_BOSS_KIT_LOGIC_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace WorldBossKit
{
    using Key = std::uint64_t;

    // ----------------------------------------------------------------------------------------------------------------
    // The graveyard lockout of one fight
    // ----------------------------------------------------------------------------------------------------------------
    class LockoutBook
    {
    public:
        // A threat-list player of this fight (the 1 s beat feeds every reference, offline ones included).
        void Seen(Key player) { _seen.insert(player); }
        bool WasSeen(Key player) const { return _seen.count(player) != 0; }

        // A player died. It counts for a player seen in this fight, or with `byThisFight` (killed by the boss or one of
        // his summons). True when it is a new death of this fight: the player was not already dead and unreleased.
        bool Died(Key player, bool byThisFight = false)
        {
            if (!byThisFight && !WasSeen(player))
                return false;
            _seen.insert(player);
            if (!_died.insert(player).second)
                return false;
            ++_deaths;
            return true;
        }

        // Resurrected in place before releasing (a battle resurrection, ruling 22 and 37): never marked.
        void Raised(Key player) { _died.erase(player); }

        // Released the spirit: true when the player died in this fight and was not raised, so the mark goes on now.
        bool Released(Key player)
        {
            if (!_died.erase(player))
                return false;
            _marked.insert(player);
            return true;
        }

        bool IsMarked(Key player) const { return _marked.count(player) != 0; }
        bool IsDead(Key player) const { return _died.count(player) != 0; }

        // The mark aura is gone without the effect (expired, removed by a GM): the book forgets it.
        void Unmark(Key player) { _marked.erase(player); }

        // The scan put the effect on a marked player: the mark is used up (the engine removes the aura).
        bool Applied(Key player)
        {
            if (!_marked.erase(player))
                return false;
            _affected.insert(player);
            return true;
        }

        std::vector<Key> Marked() const { return { _marked.begin(), _marked.end() }; }
        std::vector<Key> SeenPlayers() const { return { _seen.begin(), _seen.end() }; }

        struct Cleared
        {
            std::vector<Key> marked;        // strip the mark
            std::vector<Key> affected;      // strip the effect
        };

        // The fight ended (evade, wipe, kill, reset, despawn; section 7 #4 A): what to strip, then an empty book.
        Cleared Clear()
        {
            Cleared out{ { _marked.begin(), _marked.end() }, { _affected.begin(), _affected.end() } };
            _seen.clear();
            _died.clear();
            _marked.clear();
            _affected.clear();
            _deaths = 0;
            return out;
        }

        std::uint32_t Deaths() const { return _deaths; }
        std::size_t SeenCount() const { return _seen.size(); }
        std::size_t DeadCount() const { return _died.size(); }
        std::size_t MarkedCount() const { return _marked.size(); }
        std::size_t AffectedCount() const { return _affected.size(); }

    private:
        std::set<Key> _seen;
        std::set<Key> _died;        // dead in this fight and not released yet
        std::set<Key> _marked;      // released: the mark is on
        std::set<Key> _affected;    // the effect landed this fight
        std::uint32_t _deaths = 0;  // every death of this fight (a player raised and killed again counts twice)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Why a fight ended
    // ----------------------------------------------------------------------------------------------------------------
    enum class FightEnd : std::uint8_t
    {
        Reset,      // Reset() with a fight still open (a respawn, a script reset)
        Evade,      // an evade that is none of the three below (no reachable target inside the leash, say)
        Leash,      // the boss stood farther than the leash from the pull point
        Wipe,       // no player seen in the fight is alive
        Gm,         // `.wbtest despawn` / a GM evade
        Kill,       // JustDied
        Despawn,    // the AI went away with the fight open (the creature left the world)
    };

    inline char const* FightEndName(FightEnd end)
    {
        switch (end)
        {
            case FightEnd::Reset: return "reset";
            case FightEnd::Evade: return "other";
            case FightEnd::Leash: return "leash";
            case FightEnd::Wipe: return "wipe";
            case FightEnd::Gm: return "gm";
            case FightEnd::Kill: return "kill";
            case FightEnd::Despawn: return "despawn";
        }
        return "?";
    }

    // A player seen in the fight keeps it from being a wipe at the evade only when alive and still at the fight: on the
    // boss's threat list, or within `presenceYd` (2D) of the pull point. A player who hit him once and left, or one
    // revived at the spirit healer hundreds of yards away, does not (review R-1 m5).
    inline bool PresentAtEvade(bool alive, bool onThreatList, float distFromAnchor2d, float presenceYd)
    {
        return alive && (onThreatList || distFromAnchor2d <= presenceYd);
    }

    // The evade line's reason: a GM's first, then a wipe (nobody of the fight alive at it, PresentAtEvade), then the
    // leash (the boss's own 2D distance from the pull point past the radius), else "other".
    inline FightEnd EvadeReasonFor(bool gm, bool anyLivingSeen, float bossDistFromAnchor2d, float radius)
    {
        if (gm)
            return FightEnd::Gm;
        if (!anyLivingSeen)
            return FightEnd::Wipe;
        if (bossDistFromAnchor2d > radius)
            return FightEnd::Leash;
        return FightEnd::Evade;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The live-fight registry
    // ----------------------------------------------------------------------------------------------------------------
    struct FightRecord
    {
        std::uint32_t map = 0;
        Key boss = 0;
        std::uint32_t entry = 0;
        std::string bossKey;                    // "azuregos" / "kazzak" (log lines)
        float anchorX = 0.f;
        float anchorY = 0.f;
        float anchorZ = 0.f;
        std::uint32_t markSpell = 0;            // 0: this boss has no lockout
        std::uint32_t effectSpell = 0;
        std::uint64_t startMs = 0;              // game time at the pull
        LockoutBook book;
    };

    // A mark to put on a releasing player (FightTable::NoteRelease).
    struct MarkOrder
    {
        Key boss = 0;
        std::string bossKey;
        std::uint32_t markSpell = 0;
    };

    // A death a fight counted (FightTable::NoteDeath): the death line's boss and its running total.
    struct DeathNote
    {
        Key boss = 0;
        std::string bossKey;
        std::uint32_t deaths = 0;
    };

    class FightTable
    {
    public:
        // Opens (or replaces) the record of (record.map, record.boss). True when a record was replaced.
        bool Open(FightRecord record)
        {
            auto const key = std::make_pair(record.map, record.boss);
            bool const replaced = _fights.count(key) != 0;
            _fights[key] = std::move(record);
            return replaced;
        }

        // Removes the record; returns it (for its book's marks), nullopt when there was none.
        std::optional<FightRecord> Close(std::uint32_t map, Key boss)
        {
            auto it = _fights.find({ map, boss });
            if (it == _fights.end())
                return std::nullopt;
            FightRecord out = std::move(it->second);
            _fights.erase(it);
            return out;
        }

        FightRecord* Find(std::uint32_t map, Key boss)
        {
            auto it = _fights.find({ map, boss });
            return it == _fights.end() ? nullptr : &it->second;
        }

        FightRecord const* Find(std::uint32_t map, Key boss) const
        {
            auto it = _fights.find({ map, boss });
            return it == _fights.end() ? nullptr : &it->second;
        }

        // Removes the records on `map` whose boss `isGone(boss)` says is gone (not on the map, dead). Returns them.
        template <typename IsGone>
        std::vector<FightRecord> PruneMap(std::uint32_t map, IsGone&& isGone)
        {
            std::vector<FightRecord> pruned;
            for (auto it = _fights.begin(); it != _fights.end();)
            {
                if (it->first.first == map && isGone(it->first.second))
                {
                    pruned.push_back(std::move(it->second));
                    it = _fights.erase(it);
                }
                else
                    ++it;
            }
            return pruned;
        }

        template <typename Fn>
        void ForEachOnMap(std::uint32_t map, Fn&& fn)
        {
            for (auto& [key, record] : _fights)
                if (key.first == map)
                    fn(record);
        }

        template <typename Fn>
        void ForEach(Fn&& fn) const
        {
            for (auto const& [key, record] : _fights)
                fn(record);
        }

        // A player died on `map`. `killer` is the killing creature's raw guid and `killerSummoner` its summoner's (0:
        // none): a death by the boss or by a unit he summoned counts even if the player was never seen. Returns the
        // fights that counted it (a death already counted, dead and unreleased, is not counted again).
        std::vector<DeathNote> NoteDeath(std::uint32_t map, Key player, Key killer = 0, Key killerSummoner = 0)
        {
            std::vector<DeathNote> notes;
            ForEachOnMap(map, [&](FightRecord& f)
            {
                bool const byFight = (killer && killer == f.boss) || (killerSummoner && killerSummoner == f.boss);
                if (f.book.Died(player, byFight))
                    notes.push_back({ f.boss, f.bossKey, f.book.Deaths() });
            });
            return notes;
        }

        // A player was resurrected on `map` (OnPlayerResurrect): unreleased deaths are forgotten (a battle res).
        void NoteRaised(std::uint32_t map, Key player)
        {
            ForEachOnMap(map, [player](FightRecord& f) { f.book.Raised(player); });
        }

        // A player released on `map`: the marks to put on, one per fight with a lockout that saw the death.
        std::vector<MarkOrder> NoteRelease(std::uint32_t map, Key player)
        {
            std::vector<MarkOrder> orders;
            ForEachOnMap(map, [&](FightRecord& f)
            {
                if (!f.markSpell)
                {
                    f.book.Raised(player);      // no lockout: the death is forgotten at release
                    return;
                }
                if (f.book.Released(player))
                    orders.push_back({ f.boss, f.bossKey, f.markSpell });
            });
            return orders;
        }

        std::size_t Size() const { return _fights.size(); }
        bool Empty() const { return _fights.empty(); }

    private:
        std::map<std::pair<std::uint32_t, Key>, FightRecord> _fights;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Test knobs and the pull latch
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kMinTestHealthPct = 1;
    std::uint32_t constexpr kMaxTestHealthPct = 100;    // a test scale only lowers health (section 7 #14 A)

    // perPlayer x pct / 100, rounded to nearest; at least 1 when perPlayer is not 0.
    constexpr std::uint32_t ScaledPerPlayer(std::uint32_t perPlayer, std::uint32_t pct)
    {
        if (!perPlayer)
            return 0;
        std::uint64_t const v = (std::uint64_t(perPlayer) * pct + 50) / 100;
        return v < 1 ? 1 : static_cast<std::uint32_t>(v);
    }

    struct TestKnobs
    {
        std::uint32_t healthPct = 100;      // 100: no scale
        std::uint32_t countFloor = 0;       // 0: no floor

        // A valid scale: 1..100 (100 removes it).
        static constexpr bool ValidPct(std::uint32_t pct)
        {
            return pct >= kMinTestHealthPct && pct <= kMaxTestHealthPct;
        }
        bool Scaled() const { return healthPct != 100; }
        bool Any() const { return Scaled() || countFloor != 0; }
        void Clear() { *this = TestKnobs{}; }
    };

    // `.wbtest` on a real spawn row (review R-1 M1): pull, count, health, clock and mech act on a summon freely, on a
    // spawn row only inside a `.wbtest force` window (now < forcedUntilMs, game time in ms).
    constexpr bool TestActionAllowed(bool isSummon, std::uint64_t nowMs, std::uint64_t forcedUntilMs)
    {
        return isSummon || nowMs < forcedUntilMs;
    }

    // Knobs armed on an idle spawn row lapse when its force window ends, so a real raid's next pull never takes a
    // test scale or floor a GM left behind. A summon keeps them (SIM-K and `.wbtest spawn` arm them before the pull).
    constexpr bool KnobsLapse(bool isSummon, bool inFight, bool anyKnob, std::uint64_t nowMs,
        std::uint64_t forcedUntilMs)
    {
        return !isSummon && !inFight && anyKnob && nowMs >= forcedUntilMs;
    }

    // A `.wbtest spawn` summon left alone (review R-1 m3) despawns after `limitMs` of idle updates in a row (alive, out
    // of combat, not evading). Counted from update diffs, not the clock, so a sim's clock jump never trips it. A limit
    // of 0 never expires (SIM-K's summons: the sim despawns its own).
    struct IdleExpiry
    {
        std::uint32_t limitMs = 0;
        std::uint32_t idleMs = 0;

        // One update: true when the summon has now been idle for the limit. A busy update starts the count again.
        bool Tick(std::uint32_t diff, bool idle)
        {
            if (!limitMs || !idle)
            {
                idleMs = 0;
                return false;
            }
            idleMs = static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t(idleMs) + diff, limitMs));
            return idleMs >= limitMs;
        }

        void Reset() { idleMs = 0; }
    };

    // The pull point: the boss's position at the first engage of a fight (the leash anchor).
    struct PullLatch
    {
        bool latched = false;
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;

        // True on the first call of a fight (it takes the point); later calls keep the first point.
        bool Latch(float px, float py, float pz)
        {
            if (latched)
                return false;
            latched = true;
            x = px;
            y = py;
            z = pz;
            return true;
        }

        void Clear() { *this = PullLatch{}; }

        float Distance2d(float px, float py) const { return std::hypot(px - x, py - y); }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The ground rule (section 3.2.5, section 7 #18 A)
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kPi = 3.14159265358979323846f;

    struct GroundRule
    {
        float maxDz = 6.f;              // the cell's floor within this of the boss's (section 7 #18 A)
        float stepRad = kPi / 4.f;      // 45 degrees between tried bearings
        std::uint32_t bearings = 8;     // the asked bearing, then +45, -45, +90, -90, +135, -135, 180
        float edgeYd = 2.f;             // rule 13: keep 2 yd from any drop
        float edgeMaxDrop = 3.f;        // a floor this much lower within edgeYd is a drop
        std::uint32_t edgeProbes = 8;   // probes on the edgeYd circle
    };

    enum class GroundVerdict : std::uint8_t
    {
        Ok,
        NoFloor,        // no floor under the cell
        OffLevel,       // the floor is more than maxDz above or below the boss's
        Edge,           // a drop within edgeYd
        Unreachable,    // not on the boss's walkable island (no path, or a detour)
    };

    inline char const* GroundVerdictName(GroundVerdict v)
    {
        switch (v)
        {
            case GroundVerdict::Ok: return "ok";
            case GroundVerdict::NoFloor: return "no floor";
            case GroundVerdict::OffLevel: return "off level";
            case GroundVerdict::Edge: return "edge";
            case GroundVerdict::Unreachable: return "unreachable";
        }
        return "?";
    }

    struct GroundSpot
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;                  // the cell's own floor (markers and landings use it)
        float bearing = 0.f;            // radians, frame bearing (0 = +x north, pi/2 = +y west)
        std::uint32_t tries = 0;        // candidates looked at, this one included
    };

    // The i-th bearing tried (0: the asked one; then alternating +step, -step, +2 step, ...), normalized to [0, 2 pi).
    inline float BearingAt(float start, std::uint32_t i, float step)
    {
        float b = start;
        if (i)
        {
            float const k = float((i + 1) / 2);
            b = (i % 2) ? start + k * step : start - k * step;
        }
        float const twoPi = 2.f * kPi;
        b = std::fmod(b, twoPi);
        return b < 0.f ? b + twoPi : b;
    }

    // One cell. `floor(x, y, refZ)` returns the floor at about refZ (std::optional<float>, nullopt: none);
    // `reach(x, y, z)` says whether the boss can walk there on his own ground. On Ok, `outZ` is the cell's floor.
    template <typename Floor, typename Reach>
    GroundVerdict CheckCell(float x, float y, float refZ, Floor&& floor, Reach&& reach, GroundRule const& rule,
        float& outZ)
    {
        std::optional<float> const z = floor(x, y, refZ);
        if (!z)
            return GroundVerdict::NoFloor;
        if (std::fabs(*z - refZ) > rule.maxDz)
            return GroundVerdict::OffLevel;
        for (std::uint32_t i = 0; i < rule.edgeProbes; ++i)
        {
            float const a = 2.f * kPi * float(i) / float(std::max<std::uint32_t>(rule.edgeProbes, 1));
            std::optional<float> const e = floor(x + rule.edgeYd * std::cos(a), y + rule.edgeYd * std::sin(a), *z);
            // A probe with no floor at about the cell's height is a wall or rising ground, not a drop.
            if (e && *z - *e > rule.edgeMaxDrop)
                return GroundVerdict::Edge;
        }
        if (!reach(x, y, *z))
            return GroundVerdict::Unreachable;
        outZ = *z;
        return GroundVerdict::Ok;
    }

    // A spot `radius` yd from (cx, cy) at `bearing` (radians), else the nearest of the stepped bearings that passes
    // the rule; nullopt when none does (the caller falls back, e.g. to the boss's own spot). `verdicts`, when given,
    // receives each tried bearing's verdict in order (the `.wbtest ground` printout).
    template <typename Floor, typename Reach>
    std::optional<GroundSpot> PickRingSpot(float cx, float cy, float cz, float radius, float bearing, Floor&& floor,
        Reach&& reach, GroundRule const& rule = {},
        std::vector<std::pair<float, GroundVerdict>>* verdicts = nullptr)
    {
        for (std::uint32_t i = 0; i < rule.bearings; ++i)
        {
            float const b = BearingAt(bearing, i, rule.stepRad);
            float const x = cx + radius * std::cos(b);
            float const y = cy + radius * std::sin(b);
            float z = cz;
            GroundVerdict const v = CheckCell(x, y, cz, floor, reach, rule, z);
            if (verdicts)
                verdicts->emplace_back(b, v);
            if (v == GroundVerdict::Ok)
                return GroundSpot{ x, y, z, b, i + 1 };
        }
        return std::nullopt;
    }

    // A random spot between minR and maxR yd of (cx, cy) that passes the rule (the Vacuum's 3-8 yd ring). `rng()`
    // returns a float in [0, 1) (two calls per try: bearing, then radius, area-uniform). nullopt after `tries`.
    template <typename Floor, typename Reach, typename Rng>
    std::optional<GroundSpot> PickAnnulusSpot(float cx, float cy, float cz, float minR, float maxR, Floor&& floor,
        Reach&& reach, Rng&& rng, std::uint32_t tries = 12, GroundRule const& rule = {})
    {
        float const lo = std::max(0.f, std::min(minR, maxR));
        float const hi = std::max(minR, maxR);
        for (std::uint32_t i = 0; i < tries; ++i)
        {
            float const b = 2.f * kPi * std::clamp(float(rng()), 0.f, 1.f);
            float const u = std::clamp(float(rng()), 0.f, 1.f);
            float const r = std::sqrt(lo * lo + u * (hi * hi - lo * lo));
            float const x = cx + r * std::cos(b);
            float const y = cy + r * std::sin(b);
            float z = cz;
            if (CheckCell(x, y, cz, floor, reach, rule, z) == GroundVerdict::Ok)
                return GroundSpot{ x, y, z, b, i + 1 };
        }
        return std::nullopt;
    }
}

#endif
