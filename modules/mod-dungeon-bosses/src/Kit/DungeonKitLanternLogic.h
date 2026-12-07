/*
 * mod-dungeon-bosses, the shared dungeon kit (Stormwind Stockade WP KT-S, HANDOFF section 3.11, section 7 #23 A, F53,
 * F54): pure rules for lights the group stands in (Bazil's hard mode Lights Out: 5 yd of clear air round each living
 * guard, 8 yd for Dextren's). No engine headers; host-tested by tests/kit_stockade_test.cpp. The engine half is
 * DungeonKitLanterns.h (LanternAssigner).
 *
 *   LanternBook      the lanterns: where, how wide, alive, darkened until when (the Flurry: 6 s); usable = alive and
 *                    not dark; InLight / LightAt for a spot (clear air)
 *   AssignLanterns   each player to a usable lantern: the tank to the one nearest the boss (with a hysteresis so a
 *                    dash does not flip it), the melee with the tank, the rest kept where they are while their lantern
 *                    stays usable and has room, else the nearest with room; re-run when a lantern dies or darkens
 *
 * Keys are raw guids; times are the caller's clock in ms.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LANTERN_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LANTERN_LOGIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <span>
#include <vector>

namespace DungeonKit
{
    using LanternKey = std::uint64_t;

    float constexpr kLanternRadiusYd = 5.f;             // HM8: 5 yd of clear air round each living guard
    float constexpr kLanternWideRadiusYd = 8.f;         // HM8: 8 yd round Dextren's guards
    std::uint32_t constexpr kLanternDarkMs = 6000;      // HM8: the Flurry puts a lantern out for 6 s

    struct Lantern
    {
        LanternKey key = 0;
        Vec2 at;
        float radius = kLanternRadiusYd;
        bool alive = true;
        std::uint64_t darkUntilMs = 0;      // dark while now < this
    };

    class LanternBook
    {
    public:
        // Adds or moves a lantern (a guard walks: call it with his spot each poll). A new lantern is alive and lit.
        void Upsert(LanternKey key, Vec2 at, float radius = kLanternRadiusYd)
        {
            if (!key)
                return;
            if (Lantern* l = Mutable(key))
            {
                l->at = at;
                l->radius = radius;
                return;
            }
            _lanterns.push_back({ key, at, radius, true, 0 });
        }

        bool SetAlive(LanternKey key, bool alive)
        {
            Lantern* l = Mutable(key);
            if (!l || l->alive == alive)
                return false;
            l->alive = alive;
            return true;
        }

        // Dark for `ms` from `nowMs` (a lantern already dark longer keeps the later end). False: unknown or dead.
        bool Darken(LanternKey key, std::uint64_t nowMs, std::uint32_t ms = kLanternDarkMs)
        {
            Lantern* l = Mutable(key);
            if (!l || !l->alive)
                return false;
            l->darkUntilMs = std::max(l->darkUntilMs, nowMs + ms);
            return true;
        }

        bool Remove(LanternKey key)
        {
            auto it = std::find_if(_lanterns.begin(), _lanterns.end(),
                [key](Lantern const& l) { return l.key == key; });
            if (it == _lanterns.end())
                return false;
            _lanterns.erase(it);
            return true;
        }

        Lantern const* Find(LanternKey key) const
        {
            for (Lantern const& l : _lanterns)
                if (l.key == key)
                    return &l;
            return nullptr;
        }

        static bool Usable(Lantern const& l, std::uint64_t nowMs) { return l.alive && nowMs >= l.darkUntilMs; }
        static bool Dark(Lantern const& l, std::uint64_t nowMs) { return l.alive && nowMs < l.darkUntilMs; }

        bool Usable(LanternKey key, std::uint64_t nowMs) const
        {
            Lantern const* l = Find(key);
            return l && Usable(*l, nowMs);
        }

        // The usable lanterns now, in the order added.
        std::vector<Lantern> UsableNow(std::uint64_t nowMs) const
        {
            std::vector<Lantern> out;
            for (Lantern const& l : _lanterns)
                if (Usable(l, nowMs))
                    out.push_back(l);
            return out;
        }

        // The usable lantern whose light holds `p` (the nearest center when several do); 0: dark there.
        LanternKey LightAt(Vec2 p, std::uint64_t nowMs) const
        {
            LanternKey best = 0;
            float bestDist = std::numeric_limits<float>::infinity();
            for (Lantern const& l : _lanterns)
            {
                if (!Usable(l, nowMs))
                    continue;
                float const d = Distance(l.at, p);
                if (d <= l.radius && d < bestDist)
                {
                    best = l.key;
                    bestDist = d;
                }
            }
            return best;
        }

        bool InLight(Vec2 p, std::uint64_t nowMs) const { return LightAt(p, nowMs) != 0; }

        std::vector<Lantern> const& All() const { return _lanterns; }
        std::size_t Size() const { return _lanterns.size(); }
        void Clear() { _lanterns.clear(); }

    private:
        Lantern* Mutable(LanternKey key)
        {
            for (Lantern& l : _lanterns)
                if (l.key == key)
                    return &l;
            return nullptr;
        }

        std::vector<Lantern> _lanterns;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Assignment (section 7 #23 A: one Stack per lantern, its carriers the players sent there)
    // ----------------------------------------------------------------------------------------------------------------

    enum class LanternRole : std::uint8_t
    {
        Tank,       // the boss's victim: brings him into a light (F54)
        Melee,      // melee damage dealers: with the tank, at the boss
        Other       // healers and ranged
    };

    struct LanternSeeker
    {
        LanternKey key = 0;     // the player
        Vec2 at;
        LanternRole role = LanternRole::Other;
    };

    struct LanternRules
    {
        // The tank keeps his lantern while it is no more than this much farther from the boss than the nearest one (a
        // dash out of the light, then back, does not flip the whole group).
        float tankHysteresisYd = 3.f;
        // Players per lantern before the next player is sent elsewhere (the tank's lantern counts its tank and melee).
        // 0: no limit. Default 2: a mark's 4 yd circle on one player then hits at most one more (designer question).
        std::uint8_t perLantern = 2;
        bool meleeWithTank = true;      // melee share the tank's lantern whatever its count
    };

    using LanternMap = std::map<LanternKey, LanternKey>;   // player -> lantern

    namespace LanternDetail
    {
        inline Lantern const* FindIn(std::span<Lantern const> usable, LanternKey key)
        {
            for (Lantern const& l : usable)
                if (l.key == key)
                    return &l;
            return nullptr;
        }

        // The nearest lantern to `p` (ties: the first added) among those under `cap` (0: no cap), else among all when
        // `anyIfFull`.
        inline Lantern const* Nearest(std::span<Lantern const> usable, Vec2 p,
            std::map<LanternKey, std::size_t> const& load, std::uint8_t cap, bool anyIfFull)
        {
            Lantern const* best = nullptr;
            float bestDist = std::numeric_limits<float>::infinity();
            for (int pass = 0; pass < 2 && !best; ++pass)
            {
                if (pass == 1 && !anyIfFull)
                    break;
                for (Lantern const& l : usable)
                {
                    auto const it = load.find(l.key);
                    std::size_t const n = it == load.end() ? 0 : it->second;
                    if (pass == 0 && cap && n >= cap)
                        continue;
                    float const d = Distance(l.at, p);
                    if (d < bestDist)
                    {
                        best = &l;
                        bestDist = d;
                    }
                }
            }
            return best;
        }
    }

    // Each seeker's lantern among `usable` (only usable lanterns: LanternBook::UsableNow). `previous` is the last
    // assignment (kept where the rules allow: no churn). No usable lantern: an empty map (nobody has light).
    //  1. Tanks: the lantern nearest the boss; a tank whose previous lantern is still usable keeps it unless the
    //     nearest is more than tankHysteresisYd nearer the boss.
    //  2. Melee: the first tank's lantern (meleeWithTank), whatever its count; with no tank, as Other.
    //  3. Others: in seeker order, first everyone whose previous lantern is usable and under the cap keeps it; then the
    //     rest take the nearest lantern under the cap (all full: the nearest; the least-loaded is not sought: the cap
    //     is a preference, the light is the rule).
    inline LanternMap AssignLanterns(std::span<LanternSeeker const> seekers, std::span<Lantern const> usable, Vec2 boss,
        LanternMap const& previous, LanternRules const& rules = {})
    {
        LanternMap out;
        if (usable.empty())
            return out;
        std::map<LanternKey, std::size_t> load;
        auto give = [&](LanternKey player, LanternKey lantern)
        {
            out[player] = lantern;
            ++load[lantern];
        };
        auto previousOf = [&](LanternKey player) -> Lantern const*
        {
            auto const it = previous.find(player);
            return it == previous.end() ? nullptr : LanternDetail::FindIn(usable, it->second);
        };

        // 1. tanks
        Lantern const* nearBoss = nullptr;
        float nearBossDist = std::numeric_limits<float>::infinity();
        for (Lantern const& l : usable)
        {
            float const d = Distance(l.at, boss);
            if (d < nearBossDist)
            {
                nearBoss = &l;
                nearBossDist = d;
            }
        }
        LanternKey tankLantern = 0;
        for (LanternSeeker const& s : seekers)
        {
            if (s.role != LanternRole::Tank || !s.key)
                continue;
            Lantern const* pick = nearBoss;
            if (Lantern const* prev = previousOf(s.key))
                if (Distance(prev->at, boss) <= nearBossDist + rules.tankHysteresisYd)
                    pick = prev;
            give(s.key, pick->key);
            if (!tankLantern)
                tankLantern = pick->key;
        }

        // 2. melee with the tank
        std::vector<LanternSeeker const*> rest;
        for (LanternSeeker const& s : seekers)
        {
            if (!s.key || s.role == LanternRole::Tank)
                continue;
            if (s.role == LanternRole::Melee && rules.meleeWithTank && tankLantern)
                give(s.key, tankLantern);
            else
                rest.push_back(&s);
        }

        // 3a. the others who can stay where they are
        std::vector<LanternSeeker const*> moving;
        for (LanternSeeker const* s : rest)
        {
            Lantern const* prev = previousOf(s->key);
            std::size_t const n = prev ? load[prev->key] : 0;
            if (prev && (!rules.perLantern || n < rules.perLantern))
                give(s->key, prev->key);
            else
                moving.push_back(s);
        }
        // 3b. the rest to the nearest with room
        for (LanternSeeker const* s : moving)
            if (Lantern const* l = LanternDetail::Nearest(usable, s->at, load, rules.perLantern, true))
                give(s->key, l->key);
        return out;
    }

    // The lanterns that changed hands between two assignments: every player whose lantern differs (absent counts as
    // lantern 0). The engine re-registers the Stacks of the lanterns involved.
    inline std::vector<LanternKey> ChangedPlayers(LanternMap const& before, LanternMap const& after)
    {
        std::vector<LanternKey> out;
        for (auto const& [player, lantern] : after)
        {
            auto const it = before.find(player);
            if (it == before.end() || it->second != lantern)
                out.push_back(player);
        }
        for (auto const& [player, lantern] : before)
            if (!after.count(player))
                out.push_back(player);
        return out;
    }

    // The carriers of each lantern under an assignment (lantern -> players, players in key order).
    inline std::map<LanternKey, std::vector<LanternKey>> CarriersByLantern(LanternMap const& assignment)
    {
        std::map<LanternKey, std::vector<LanternKey>> out;
        for (auto const& [player, lantern] : assignment)
            out[lantern].push_back(player);
        return out;
    }
}

#endif
