/*
 * mod-dungeon-bosses, Molten Core (map 409): the pure rules of the shared Molten Core kit (WP KT-MC; HANDOFF 3.11):
 * the marching Firesworn's clock, a pack's health split, the queue of a hit-burned curse, the chain of lit pools. No
 * engine header: tests/mcore_kit_test.cpp includes it as it is. Engine half: MoltenCoreKit.h.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_KIT_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_KIT_LOGIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace MoltenCoreKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // The marching Firesworn (Garr's call, the brand of Blaz)
    // ----------------------------------------------------------------------------------------------------------------

    enum class MarchStep : std::uint8_t
    {
        Marching,
        Channel,        // it touched its goal: rooted, killable no more, bursting when the channel ends
        Kneel,          // killed first: held at 1 health, bursting when the kneel ends
        Burst,          // over
    };

    struct MarchTiming
    {
        std::uint32_t channelMs = 5000;
        std::uint32_t kneelMs = 3000;
    };

    // Marching until the first of a touch or a kill; neither can change the other afterwards.
    class MarchClock
    {
    public:
        explicit MarchClock(MarchTiming timing = {}) : _timing(timing) { }

        bool Touch()
        {
            if (_step != MarchStep::Marching)
                return false;
            Enter(MarchStep::Channel);
            return true;
        }

        bool Kill()
        {
            if (_step != MarchStep::Marching)
                return false;
            Enter(MarchStep::Kneel);
            return true;
        }

        // True in the one step it bursts.
        bool Update(std::uint32_t diffMs)
        {
            if (_step != MarchStep::Channel && _step != MarchStep::Kneel)
                return false;
            _killed = _step == MarchStep::Kneel;
            _ms += diffMs;
            if (_ms < (_killed ? _timing.kneelMs : _timing.channelMs))
                return false;
            _step = MarchStep::Burst;
            return true;
        }

        MarchStep Step() const { return _step; }
        bool Killed() const { return _killed || _step == MarchStep::Kneel; }
        std::uint32_t LeftMs() const
        {
            if (_step != MarchStep::Channel && _step != MarchStep::Kneel)
                return 0;
            std::uint32_t const whole = _step == MarchStep::Kneel ? _timing.kneelMs : _timing.channelMs;
            return whole > _ms ? whole - _ms : 0;
        }

    private:
        void Enter(MarchStep step)
        {
            _step = step;
            _ms = 0;
        }

        MarchTiming _timing;
        MarchStep _step = MarchStep::Marching;
        std::uint32_t _ms = 0;
        bool _killed = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Health shared over a pack
    // ----------------------------------------------------------------------------------------------------------------

    // `total` split by `weights` (a weight 0 gets 1 health); every share at least 1, the remainder on the first
    // weighted member, so the shares of the weighted members add up to `total`.
    inline std::vector<std::uint32_t> SplitHealth(std::uint64_t total, std::vector<float> const& weights)
    {
        double sum = 0.;
        for (float const w : weights)
            sum += std::max(0.f, w);
        std::vector<std::uint32_t> out(weights.size(), 1);
        if (sum <= 0.)
            return out;
        std::uint64_t given = 0;
        std::size_t first = weights.size();
        for (std::size_t i = 0; i < weights.size(); ++i)
        {
            if (weights[i] <= 0.f)
                continue;
            if (first == weights.size())
                first = i;
            double const share = double(total) * double(weights[i]) / sum;
            double const top = double(std::numeric_limits<std::uint32_t>::max());
            out[i] = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::min(share, top)));
            given += out[i];
        }
        if (given < total && total - given < std::numeric_limits<std::uint32_t>::max() - out[first])
            out[first] += static_cast<std::uint32_t>(total - given);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A curse a hit burns off: the damage hook only counts here, the owner's update takes the stacks (rule 11)
    // ----------------------------------------------------------------------------------------------------------------

    class BurnQueue
    {
    public:
        void Note(std::uint64_t who, std::uint32_t hits = 1) { _hits[who] += hits; }

        // Everything queued, once.
        std::vector<std::pair<std::uint64_t, std::uint32_t>> Drain()
        {
            std::vector<std::pair<std::uint64_t, std::uint32_t>> out(_hits.begin(), _hits.end());
            std::sort(out.begin(), out.end());
            _hits.clear();
            return out;
        }

        bool Empty() const { return _hits.empty(); }

    private:
        std::unordered_map<std::uint64_t, std::uint32_t> _hits;
    };

    // The stacks left after `hits` hits that take `perHit` each.
    constexpr std::uint32_t BurnedDown(std::uint32_t stacks, std::uint32_t hits, std::uint32_t perHit)
    {
        std::uint64_t const gone = std::uint64_t(hits) * perHit;
        return gone >= stacks ? 0u : static_cast<std::uint32_t>(stacks - gone);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lava pools: which ones a lit pool lights in turn (Magmadar heroic)
    // ----------------------------------------------------------------------------------------------------------------

    struct PoolSpot
    {
        std::uint32_t id = 0;
        DungeonKit::Vec2 at;
        float radius = 4.f;
    };

    // The pools of `all` a blast of `yd` around `from` reaches (its center within `yd`), `from` itself left out;
    // `done` are the ids already lit.
    inline std::vector<std::uint32_t> PoolsReached(std::vector<PoolSpot> const& all, PoolSpot const& from, float yd,
        std::vector<std::uint32_t> const& done)
    {
        std::vector<std::uint32_t> out;
        for (PoolSpot const& p : all)
            if (p.id != from.id && DungeonKit::Distance(p.at, from.at) <= yd
                && std::find(done.begin(), done.end(), p.id) == done.end())
                out.push_back(p.id);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Shapes in the air: what was thrown and has not landed, so that an end path can take it off
    // ----------------------------------------------------------------------------------------------------------------

    template <class Handle>
    class InFlight
    {
    public:
        // Kept a little past its landing: the resolve runs on the registry's clock, not on the owner's.
        static constexpr std::uint32_t kSlackMs = 1000;

        void Add(Handle const& handle, std::uint32_t landsInMs) { _all.push_back({ handle, landsInMs + kSlackMs }); }

        void Tick(std::uint32_t diffMs)
        {
            std::erase_if(_all, [diffMs](One& one)
            {
                one.leftMs = one.leftMs > diffMs ? one.leftMs - diffMs : 0;
                return one.leftMs == 0;
            });
        }

        // Everything still in the air, once.
        std::vector<Handle> TakeAll()
        {
            std::vector<Handle> out;
            for (One const& one : _all)
                out.push_back(one.handle);
            _all.clear();
            return out;
        }

        std::size_t Count() const { return _all.size(); }

    private:
        struct One
        {
            Handle handle;
            std::uint32_t leftMs = 0;
        };

        std::vector<One> _all;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The bot sent to a standard
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t kPullerStuckMs = 15000;     // 60 yd of running and the pull itself fit in it
    constexpr float kPullerThereYd = 10.f;              // the click's range: it is at work, not stuck

    // The bot named `sentMs` ago keeps the job. Not when it cannot act, nor when it is still on its way long after it
    // should have been there.
    constexpr bool KeepsPull(bool counts, bool controlled, std::uint32_t sentMs, float yd)
    {
        return counts && !controlled && (sentMs < kPullerStuckMs || yd <= kPullerThereYd);
    }
}

#endif
