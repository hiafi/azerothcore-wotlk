/*
 * mod-dungeon-bosses, Molten Core: Ragnaros's floor as data. For his drill (DrillMoltenCoreBosses.cpp rows 5 to 7):
 * the sim has no Molten Core, so what is lava there is laid as circles here. The boss reads the map's own mesh; from
 * here he and his drill take the melee bots' places (ruling R2: MeleePlace). No engine header: pure, and
 * tests/mcore_ragnaros_test.cpp includes it as it is.
 *
 * Source: the walk polygons of map 409's own movement tiles, not the 15 degree table of the navmesh report: each square
 * yard is dry when its middle lies on a ground polygon that can be walked to from where the raid comes in (Majordomo's
 * pool) and has no lava over it. The circles were fitted to every other square (lava, void, rock) out to kOutYd. Error:
 * 0.8 in 100 dry squares lie under a circle and 4 in 100 of the others under none (9 on the ledge, 2 from there to 50
 * yd), all of them slivers along the shore.
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_FLOOR_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_FLOOR_H

#include "RagnarosLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Places are yards from his middle (kRagnarosCenter), x and y as on the map.
namespace McRagnaros::Floor
{
    struct Pool
    {
        float x;
        float y;
        float r;
    };

    constexpr float kOutYd = 72.f;              // the data ends here; a throw from 52 yd out still lands on it
    inline constexpr std::array<Pool, 98> kPools{ {
        { -71.5f, -3.5f, 7.2f }, { -27.5f, -2.5f, 5.7f }, { -71.5f, -7.5f, 8.5f }, { -56.5f, -8.5f, 1.4f },
        { -52.5f, -8.5f, 2.2f }, { -70.5f, -14.5f, 6.0f }, { -28.5f, -7.5f, 3.2f }, { -59.5f, -17.5f, 2.0f },
        { -68.5f, -21.5f, 5.0f }, { -58.5f, -22.5f, 2.2f }, { -58.5f, -31.5f, 6.3f }, { -62.5f, -34.5f, 9.2f },
        { -11.5f, -7.5f, 2.2f }, { -47.5f, -37.5f, 1.4f }, { -55.5f, -45.5f, 6.3f }, { -47.5f, -43.5f, 1.4f },
        { -48.5f, -52.5f, 5.7f }, { -29.5f, -35.5f, 2.8f }, { -43.5f, -56.5f, 7.3f }, { -27.5f, -37.5f, 4.0f },
        { -38.5f, -59.5f, 8.2f }, { -24.5f, -38.5f, 4.0f }, { -18.5f, -33.5f, 2.2f }, { -27.5f, -62.5f, 7.3f },
        { -16.5f, -39.5f, 7.1f }, { -11.5f, -41.5f, 7.3f }, { -18.5f, -69.5f, 11.2f }, { -10.5f, -70.5f, 9.5f },
        { -4.5f, -44.5f, 8.0f }, { 1.5f, -71.5f, 8.0f }, { 4.5f, -43.5f, 7.1f }, { 7.5f, -54.5f, 2.2f },
        { 13.5f, -70.5f, 6.3f }, { 14.5f, -55.5f, 6.4f }, { 11.5f, -33.5f, 2.8f }, { 14.5f, -39.5f, 7.8f },
        { 20.5f, -55.5f, 8.0f }, { 26.5f, -60.5f, 11.0f }, { 17.5f, -38.5f, 8.2f }, { 1.5f, -2.5f, 11.7f },
        { 18.5f, -30.5f, 2.2f }, { 24.5f, -37.5f, 8.9f }, { 6.5f, -8.5f, 6.7f }, { 39.5f, -49.5f, 10.0f },
        { 42.5f, -34.5f, 18.4f }, { 41.5f, -32.5f, 19.0f }, { 40.5f, -24.5f, 16.2f }, { 62.5f, -30.5f, 2.0f },
        { 43.5f, -18.5f, 16.5f }, { 39.5f, -11.5f, 13.5f }, { 52.5f, -12.5f, 10.0f }, { 59.5f, -9.5f, 8.6f },
        { 61.5f, -7.5f, 8.6f }, { 35.5f, -3.5f, 11.7f }, { 62.5f, -2.5f, 7.3f }, { 63.5f, 3.5f, 6.7f },
        { 32.5f, 4.5f, 9.1f }, { 63.5f, 10.5f, 5.8f }, { 61.5f, 16.5f, 6.1f }, { 59.5f, 23.5f, 6.1f },
        { 29.5f, 12.5f, 9.4f }, { 57.5f, 29.5f, 7.1f }, { 28.5f, 15.5f, 9.5f }, { 56.5f, 35.5f, 7.1f },
        { 52.5f, 43.5f, 8.1f }, { 27.5f, 24.5f, 10.4f }, { 26.5f, 24.5f, 10.6f }, { 49.5f, 50.5f, 4.5f },
        { 41.5f, 51.5f, 4.1f }, { 21.5f, 29.5f, 9.2f }, { 37.5f, 55.5f, 5.0f }, { 34.5f, 57.5f, 4.5f },
        { 20.5f, 38.5f, 5.8f }, { 22.5f, 43.5f, 2.2f }, { 10.5f, 31.5f, 8.9f }, { 7.5f, 32.5f, 9.2f },
        { -4.5f, 32.5f, 8.9f }, { -12.5f, 28.5f, 10.0f }, { -29.5f, 65.5f, 3.6f }, { -36.5f, 61.5f, 6.3f },
        { -41.5f, 57.5f, 5.0f }, { -45.5f, 55.5f, 5.0f }, { -19.5f, 20.5f, 10.6f }, { -49.5f, 51.5f, 3.6f },
        { -0.5f, 0.5f, 13.0f }, { -53.5f, 47.5f, 5.0f }, { -57.5f, 42.5f, 3.6f }, { -59.5f, 40.5f, 3.6f },
        { -61.5f, 36.5f, 2.2f }, { -26.5f, 14.5f, 9.9f }, { -22.5f, 11.5f, 13.6f }, { -64.5f, 29.5f, 4.5f },
        { -66.5f, 27.5f, 5.8f }, { -6.5f, 2.5f, 10.0f }, { -68.5f, 21.5f, 5.4f }, { -69.5f, 16.5f, 5.0f },
        { -27.5f, 3.5f, 9.2f }, { -71.5f, 6.5f, 6.0f } } };

    // No lava within `clearYd` of it.
    inline bool Dry(Vec2 at, float clearYd = 0.f)
    {
        if (std::hypot(at.x, at.y) + clearYd > kOutYd)
            return false;
        return std::none_of(kPools.begin(), kPools.end(), [at, clearYd](Pool const& p)
        {
            return std::hypot(at.x - p.x, at.y - p.y) < p.r + clearYd;
        });
    }

    // The way over dry ground, in steps of a yard, from `from` to the nearest place `good` holds for, at most `mostYd`.
    // Who starts in the lava may wade out of it.
    template <typename Good>
    std::optional<float> WayTo(Vec2 from, float mostYd, Good const& good)
    {
        struct Step
        {
            int x;
            int y;
        };
        constexpr Step kSteps[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 },
            { -1, -1 }, { 2, 1 }, { 2, -1 }, { -2, 1 }, { -2, -1 }, { 1, 2 }, { 1, -2 }, { -1, 2 }, { -1, -2 } };
        int const reach = int(mostYd) + 1;
        int const side = 2 * reach + 1;
        auto const index = [reach, side](int x, int y) { return std::size_t((y + reach) * side + x + reach); };
        auto const at = [from](int x, int y) { return Vec2{ from.x + float(x), from.y + float(y) }; };
        std::vector<char> dry(std::size_t(side) * std::size_t(side));
        for (int y = -reach; y <= reach; ++y)
            for (int x = -reach; x <= reach; ++x)
                dry[index(x, y)] = Dry(at(x, y));
        std::vector<float> way(dry.size(), -1.f);
        std::vector<char> done(dry.size());
        way[index(0, 0)] = 0.f;
        while (true)
        {
            std::optional<Step> next;
            for (int y = -reach; y <= reach; ++y)
                for (int x = -reach; x <= reach; ++x)
                    if (std::size_t const i = index(x, y); way[i] >= 0.f && !done[i]
                        && (!next || way[i] < way[index(next->x, next->y)]))
                        next = Step{ x, y };
            if (!next || way[index(next->x, next->y)] > mostYd)
                return std::nullopt;
            std::size_t const here = index(next->x, next->y);
            if (good(at(next->x, next->y)))
                return way[here];
            done[here] = 1;
            for (Step const& s : kSteps)
            {
                int const x = next->x + s.x;
                int const y = next->y + s.y;
                if (std::abs(x) > reach || std::abs(y) > reach)
                    continue;
                std::size_t const i = index(x, y);
                // A long step passes between the squares on either side of its middle.
                bool const over = !dry[here] || (dry[i] && (std::abs(s.x) + std::abs(s.y) < 3
                    || dry[index(next->x + s.x / 2, next->y + s.y / 2)]));
                float const yd = way[here] + std::hypot(float(s.x), float(s.y));
                if (over && (way[i] < 0.f || yd < way[i]))
                    way[i] = yd;
            }
        }
    }

    // Where one lands who is thrown `yards` straight away from him.
    inline Vec2 Thrown(Vec2 from, float yards)
    {
        return DungeonKit::Advance(from, DungeonKit::BearingTo({ 0.f, 0.f }, from), yards);
    }

    // How far a Wrath's carrier has to walk to an answer: outside every band of `mask` and thrown from there onto dry
    // ground. One band burns as the throws leave. Near and middle together would burn later (FlamesWarnMs), so nobody
    // might land in them either: no Wrath comes while they are marked any more (ruling R1, WrathSlot). None within
    // `mostYd`: nullopt. Traps are left out: a step aside clears one.
    inline std::optional<float> AnswerYd(Vec2 from, std::uint32_t mask, float mostYd)
    {
        auto const burns = [mask](Vec2 at)
        {
            float const yd = std::hypot(at.x, at.y);
            for (std::size_t i = 0; i < kBands.size(); ++i)
                if ((mask & (1u << i)) && yd >= kBands[i].inner && yd <= kBands[i].outer)
                    return true;
            return false;
        };
        bool const later = FlamesWarnMs(mask) > Tune::kFlamesWarnMs;
        return WayTo(from, mostYd, [&burns, later](Vec2 at)
        {
            Vec2 const to = Thrown(at, Tune::kThrowYd);
            return Dry(at) && !burns(at) && Dry(to) && !(later && burns(to));
        });
    }

    // The nearest dry place to `at` with `clearYd` round it, at most `mostYd` off.
    inline std::optional<Vec2> DryNear(Vec2 at, float clearYd, float mostYd)
    {
        constexpr int kTurns = 16;
        for (float yd = 0.f; yd <= mostYd; yd += 1.f)
            for (int i = 0; i < (yd > 0.f ? kTurns : 1); ++i)
                if (Vec2 const spot = DungeonKit::Advance(at, DungeonKit::kTwoPi * float(i) / float(kTurns), yd);
                    Dry(spot, clearYd))
                    return spot;
        return std::nullopt;
    }

    // ---- where the raid stands -------------------------------------------------------------------------------------

    // Stage 1, up to the first Splitting Blow: everybody within 10 yd of Majordomo's pool, where they came in. It lies
    // on the ledge 21 yd from him: in the melee's reach and in every caster's, so nothing sends a bot elsewhere.
    constexpr Vec2 kPool{ kMajordomoAtRagnaros.x - kRagnarosCenter.x, kMajordomoAtRagnaros.y - kRagnarosCenter.y };
    // Later on they come back from outside, from the Sons: the way in reaches the ledge at 203 to 229 degrees. Melee
    // and tanks have him in reach there. The melee bots are told to stand there from stage 2 on (ruling R2): the only
    // side from which the fire over the ledge, and over the ground outside it, can be left in time.
    constexpr float kMouthDeg = 216.f;
    constexpr float kMouthYd = 21.f;
    constexpr float kMouthRoomYd = 13.f;        // the melee's places lie within this of it: 195 to 243 degrees
    constexpr float kLedgeFromYd = 13.f;
    constexpr float kMeleeMostYd = 22.5f;       // his reach of 20 and theirs
    // Casters stop where he comes into range: 30 yd and his reach.
    constexpr float kStripFromYd = 40.f;
    constexpr float kStripYd = 45.f;
    constexpr float kStripToYd = 48.f;
    constexpr float kApartYd = 2.f;

    // The place nearest `to` in the ring from `fromYd` to `toYd`, a yard from any lava and `apartYd` from every one of
    // `taken`.
    inline std::optional<Vec2> StandNear(Vec2 to, float fromYd, float toYd, std::vector<Vec2> const& taken,
        float apartYd = kApartYd)
    {
        std::optional<Vec2> best;
        float bestYd = 0.f;
        int const reach = int(toYd) + 1;
        for (int y = -reach; y <= reach; ++y)
            for (int x = -reach; x <= reach; ++x)
            {
                Vec2 const at{ float(x), float(y) };
                float const out = std::hypot(at.x, at.y);
                float const yd = DungeonKit::Distance(at, to);
                if (out < fromYd || out > toYd || (best && yd >= bestYd) || !Dry(at, 1.f)
                    || std::any_of(taken.begin(), taken.end(), [at, apartYd](Vec2 t)
                        { return DungeonKit::Distance(t, at) < apartYd; }))
                    continue;
                best = at;
                bestYd = yd;
            }
        return best;
    }

    // The place at the ledge's mouth for one more, off every trap and with dry ground behind him for the Hand's throw.
    inline std::optional<Vec2> MeleePlace(std::vector<Vec2> const& taken, std::vector<TrapSpot> const& traps)
    {
        Vec2 const mouth = DungeonKit::Advance({ 0.f, 0.f }, kMouthDeg * DungeonKit::kPi / 180.f, kMouthYd);
        std::vector<Vec2> no = taken;
        // Past the last of them nobody is at the mouth any more.
        while (std::optional<Vec2> const at = StandNear(mouth, kLedgeFromYd, kMeleeMostYd - 1.f, no))
        {
            if (DungeonKit::Distance(*at, mouth) > kMouthRoomYd)
                break;
            if (Dry(Thrown(*at, Tune::kThrowYd)) && std::none_of(traps.begin(), traps.end(), [at](TrapSpot const& t)
                { return DungeonKit::Distance(t.at, *at) < Tune::kMeleeTrapClearYd; }))
                return at;
            no.push_back(*at);
        }
        return std::nullopt;
    }

    enum class Job : std::uint8_t
    {
        Melee,          // and the tanks
        Ranged,
        Healer
    };

    // One place for each of `raid`, in its order. `pull`: stage 1.
    inline std::vector<Vec2> Stand(std::vector<Job> const& raid, bool pull)
    {
        std::vector<Vec2> out;
        Vec2 const mouth = DungeonKit::Advance({ 0.f, 0.f }, kMouthDeg * DungeonKit::kPi / 180.f, kMouthYd);
        std::size_t const casters = std::size_t(std::count(raid.begin(), raid.end(), Job::Ranged));
        std::size_t caster = 0;
        for (Job const job : raid)
        {
            Vec2 to = pull ? kPool : mouth;
            float from = kLedgeFromYd;
            float most = kMeleeMostYd;
            if (!pull && job != Job::Melee)
            {
                // The ranged spread as the Sons rose; the healers near enough to the tanks.
                Point3 const& rise = kSonRise[caster * kSonRise.size() / std::max<std::size_t>(1, casters)
                    % kSonRise.size()];
                Vec2 const out2{ rise.x - kRagnarosCenter.x, rise.y - kRagnarosCenter.y };
                caster += job == Job::Ranged;
                float const bearing = job == Job::Ranged ? DungeonKit::BearingTo({ 0.f, 0.f }, out2)
                    : kMouthDeg * DungeonKit::kPi / 180.f;
                to = DungeonKit::Advance({ 0.f, 0.f }, bearing, kStripYd);
                from = kStripFromYd;
                most = kStripToYd;
            }
            else if (pull)
                most = 26.f;
            std::optional<Vec2> at;
            if (!pull && job == Job::Melee)
                at = MeleePlace(out, {});
            if (!at)
                at = StandNear(to, from, most, out);
            out.push_back(at ? *at : to);
        }
        return out;
    }
}

#endif
