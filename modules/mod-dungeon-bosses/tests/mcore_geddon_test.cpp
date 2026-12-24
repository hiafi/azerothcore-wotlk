// Host tests for GeddonLogic.h (D6, Baron Geddon): the bombs' clocks, the jump, the bots' lines (a run of the whole
// fight at 20 and 40 players, normal and heroic), the lava, the walk, the numbers, the registry's budget and the brand
// beats against his busy window.
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/GeddonLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace McGeddon;

namespace
{
    constexpr std::uint32_t kTick = 100;
    constexpr std::uint32_t kStep = 500;        // the bots' fight
    constexpr Vec2 kHim = kSettle.XY();

    std::uint32_t PerWave(std::uint32_t players)
    {
        return std::max<std::uint32_t>(1, (players + Tune::kBombPer / 2) / Tune::kBombPer);
    }

    void TestSlot()
    {
        CHECK(kSlot == SLOT_GEDDON);
        CHECK(kBossEntries[kSlot] == NPC_BARON_GEDDON);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        for (std::uint32_t id = kSpellFirst; id <= kSpellLast; ++id)
            CHECK(kSpellsGeddon.Contains(id));
        for (std::uint32_t const tag : { TAG_BOMB, TAG_CATCH, TAG_KEEP_CLEAR, TAG_CARRY_SPOT, TAG_MISTAKE,
            TAG_BOMB_RAID, TAG_INFERNO, TAG_INFERNO_HIT, TAG_ARMAGEDDON, TAG_LAVA })
            CHECK(kDrillTagsGeddon.Contains(tag));
    }

    void TestNumbers()
    {
        CHECK(kHealthPerPlayer[kSlot].normal == 320000 && kHealthPerPlayer[kSlot].heroic == 415000);
        float sum = 0.f;
        for (float const pct : kInfernoPct)
            sum += pct;
        CHECK(sum == 150.f);
        CHECK(kInfernoPct.front() == 5.f && kInfernoPct.back() == 50.f);
        // Four carriers a bomb, on heroic too: free again for the fourth jump after theirs, not for the third.
        CHECK(Tune::kScorchedMs > 2 * Tune::kFuseMs && Tune::kScorchedMs < 3 * Tune::kFuseMs);
        // The catch is out of the Explosion and within the jump; the ring keeps everyone else farther off.
        CHECK(Tune::kCatchYd - Tune::kCatchRadius > Tune::kBombYd && Tune::kCatchYd < Tune::kJumpYd);
        CHECK(Tune::kKeepClearTightYd >= Tune::kCatchYd + Tune::kCatchRadius);
        // The throw stays under the height a fall hurts from (13.48 yd; gravity 19.29).
        CHECK(Tune::kThrowSpeedZ * Tune::kThrowSpeedZ / (2.f * 19.29f) < 8.f);
        // The lava is down across each Inferno, and dry floor comes back before the next warning's flood.
        CHECK(Tune::kWaveAtMs + Tune::kWaveWarnMs < Tune::kInfernoAtMs + Tune::kInfernoMs);
        CHECK(Tune::kWaveWarnMs + Tune::kWaveFloodMs < Tune::kLoopMs);
    }

    void TestClocks()
    {
        // At 20: 0:10, 1:25, 2:40, 3:55, and the wall at 5:10.
        std::vector<std::uint32_t> times;
        for (std::uint32_t t = 0; t < 320000; t += kTick)
            for (NewBomb const& b : NewBombs(t, t + kTick, 1))
            {
                CHECK(b.index == 0 && b.wave == times.size());
                times.push_back(b.at);
            }
        CHECK((times == std::vector<std::uint32_t>{ 10000, 85000, 160000, 235000, 310000 }));
        CHECK(BombsBy(9999, 1) == 0 && BombsBy(10000, 1) == 1 && BombsBy(285000, 1) == 4 && BombsBy(310000, 1) == 5);
        CHECK(BombsBy(13999, 2) == 1 && BombsBy(14000, 2) == 2 && BombsBy(285000, 2) == 8);
        CHECK(PerWave(10) == 1 && PerWave(20) == 1 && PerWave(29) == 1 && PerWave(30) == 2 && PerWave(40) == 2);
        // Under 16 players every second wave only: 0:10, 2:40, and the third bomb, his wall there, at 5:10.
        CHECK(WaveStep(10) == 2 && WaveStep(15) == 2 && WaveStep(16) == 1 && WaveStep(40) == 1);
        std::vector<std::uint32_t> few;
        for (std::uint32_t t = 0; t < 320000; t += kTick)
            for (NewBomb const& b : NewBombs(t, t + kTick, 1, 2))
                few.push_back(b.at);
        CHECK((few == std::vector<std::uint32_t>{ 10000, 160000, 310000 }));
        // A wave's bombs share the raid's damage.
        CHECK(BombRaidPct(1) == 5.f && BombRaidPct(2) == 2.5f && BombRaidPct(0) == 5.f);
        // A long step loses none.
        CHECK(NewBombs(0, 100000, 2).size() == 4);

        // Every bomb explodes on its own second, at 20 and at 40, for the whole fight, without a push.
        for (std::uint32_t const per : { 1u, 2u })
        {
            std::vector<std::uint32_t> due;
            for (NewBomb const& b : NewBombs(0, 300000, per))
            {
                std::uint32_t const at = FreeSecond(b.at + Tune::kFuseMs, due);
                CHECK(at == b.at + Tune::kFuseMs);
                due.push_back(at);
            }
            CHECK(due.size() == 4 * per);
        }
        // One that went astray (3 s) finds a second of its own.
        CHECK(FreeSecond(21000, { 13000, 40000 }) == 22000);
        CHECK(FreeSecond(21000, {}) == 21000);
        std::vector<std::uint32_t> full;
        for (std::uint32_t s = 0; s < 8; ++s)
            full.push_back(80000 + 1000 * s);
        CHECK(FreeSecond(90000, full) == 90000);

        CHECK(Strikes(4900, 5000, Tune::kIgniteAtMs, Tune::kLoopMs));
        CHECK(!Strikes(5000, 5100, Tune::kIgniteAtMs, Tune::kLoopMs));
        CHECK(!Strikes(0, 4999, Tune::kIgniteAtMs, Tune::kLoopMs));
        CHECK(Strikes(34950, 35050, Tune::kIgniteAtMs, Tune::kLoopMs));
        CHECK(Strikes(0, 20000, Tune::kInfernoAtMs, Tune::kLoopMs));
    }

    void TestJump()
    {
        std::vector<JumpCandidate> c(5);
        c[0].yd = 5.f;      // his tank
        c[0].hisTank = true;
        c[1].yd = 8.f;      // the old carrier
        c[1].scorched = true;
        c[2].yd = 10.f;     // the next line's carrier
        c[2].carries = true;
        c[3].yd = 24.f;
        c[4].yd = 18.f;
        CHECK(PickNearest(c) == std::size_t(4));
        c[4].outOfPlay = true;
        CHECK(PickNearest(c) == std::size_t(3));
        c[3].yd = 40.5f;
        CHECK(!PickNearest(c));
        // Astray: the one out of reach first, then even a Scorched one, never his tank or a carrier.
        auto const first = [](std::uint32_t) { return 0u; };
        CHECK(PickStray(c, first) == std::size_t(3));
        c[3].carries = true;
        CHECK(PickStray(c, first) == std::size_t(1));
        c[1].outOfPlay = true;
        CHECK(!PickStray(c, first));

        std::vector<CatchCandidate> b(5);
        b[0] = { Duty::Melee, 0, false, false, 3.f };
        b[1] = { Duty::Healer, 12000, false, false, 5.f };
        b[2] = { Duty::Ranged, 0, false, false, 20.f };
        b[3] = { Duty::Healer, 4000, false, false, 30.f };
        b[4] = { Duty::Healer, 0, true, false, 1.f };
        CHECK(PickCatcher(b, 8000) == std::size_t(3));          // the burn is over before the Explosion
        CHECK(PickCatcher(b, 4000) == std::size_t(2));
        CHECK(PickCatcher(b, 3000) == std::size_t(0));          // 14 yd is all a short fuse allows
        b[3].yd = 60.f;
        CHECK(PickCatcher(b, 8000) == std::size_t(2));          // too far to be there in time
        b[0].hisTank = b[2].hisTank = b[3].hisTank = true;
        CHECK(!PickCatcher(b, 8000));
    }

    struct Burst
    {
        int carrier = -1;
        std::vector<int> hits;
        bool mistake = false;
        bool lost = false;
    };

    // Two bombs that explode in one update, with one player in reach of both, as the boss file resolves them: the
    // jumps through HasBomb and PickNearest, then the mistakes' bombs.
    void TestTwoBursts()
    {
        // 0 his tank, 1 and 2 the carriers side by side, 3 the one both would take, 4 farther off, 5 out of reach.
        std::array<float, 6> constexpr at{ { 0.f, 1.f, 3.f, 6.f, 12.f, 70.f } };
        for (bool const swapped : { false, true })
        {
            std::vector<int> lines{ 1, 2 };             // each line's carrier
            std::array<bool, 6> armed{};                // both bombs are gone off: no aura on 1 or 2
            std::array<bool, 6> mistakes{};
            std::array<bool, 6> scorched{};
            std::vector<Burst> blasts{ { 1, { 0, 2, 3, 4 }, false, false }, { 2, { 0, 1, 3, 4 }, false, false } };
            if (swapped)
                std::swap(blasts[0], blasts[1]);
            std::vector<int> order;
            ResolveBlasts(blasts, [&](Burst const& b)
            {
                order.push_back(b.carrier);
                auto const line = std::find(lines.begin(), lines.end(), b.carrier);
                CHECK(line != lines.end());
                scorched[std::size_t(b.carrier)] = true;
                std::vector<JumpCandidate> pool;
                for (int i = 0; i < 6; ++i)
                {
                    JumpCandidate c;
                    c.yd = std::fabs(at[std::size_t(i)] - at[std::size_t(b.carrier)]);
                    c.scorched = i == b.carrier || scorched[std::size_t(i)];
                    c.carries = HasBomb(i, b.carrier, armed[std::size_t(i)] || mistakes[std::size_t(i)], lines);
                    c.hisTank = i == 0;
                    pool.push_back(c);
                }
                std::optional<std::size_t> const next = PickNearest(pool);
                CHECK(next.has_value());
                if (!next)
                    return;
                *line = int(*next);
                armed[*next] = true;
            }, [&](Burst const& b)
            {
                order.push_back(10 + b.carrier);
                for (int const i : b.hits)
                    if (!armed[std::size_t(i)] && !mistakes[std::size_t(i)])
                        mistakes[std::size_t(i)] = true;
            });
            int const first = blasts[0].carrier;
            int const second = blasts[1].carrier;
            CHECK((order == std::vector<int>{ first, second, 10 + first, 10 + second }));
            // The first takes the shared one, the second the next: never each other's carrier, never one player twice.
            CHECK(lines[std::size_t(first - 1)] == 3 && lines[std::size_t(second - 1)] == 4);
            // The mistakes' bombs go to the others that were hit, not to the two new carriers.
            CHECK(!mistakes[3] && !mistakes[4] && mistakes[0] && mistakes[1] && mistakes[2] && !mistakes[5]);
        }

        // Alone in reach of both: one of them goes astray and never lands on the same player.
        std::vector<int> const lines{ 3, 2 };
        std::vector<JumpCandidate> pool(1);
        pool[0].yd = 3.f;
        pool[0].carries = HasBomb(3, 2, true, lines);
        CHECK(!PickNearest(pool));
        CHECK(HasBomb(2, 1, false, std::vector<int>{ 1, 2 }) && !HasBomb(1, 1, false, std::vector<int>{ 1, 2 }));

        // A mistake's bomb and a lost one: the first never jumps, the second never exploded.
        std::uint32_t jumps = 0;
        std::uint32_t hits = 0;
        ResolveBlasts(std::vector<Burst>{ { 1, {}, true, false }, { 2, {}, false, true } },
            [&jumps](Burst const& b) { jumps += b.carrier == 2; }, [&hits](Burst const& b) { hits += b.carrier; });
        CHECK(jumps == 1 && hits == 1);
    }

    void TestLava()
    {
        for (std::uint32_t last = 0; last < 3; ++last)
        {
            std::set<std::uint32_t> next;
            for (std::uint32_t roll = 0; roll < 6; ++roll)
                next.insert(NextSector(last, roll));
            CHECK(next.size() == 2 && !next.count(last));
        }
        std::set<std::uint32_t> any;
        for (std::uint32_t roll = 0; roll < 3; ++roll)
            any.insert(NextSector(kNoSector, roll));
        CHECK(any.size() == 3);

        Arena const room = ArenaFor(SLOT_SHAZZRAH);
        std::uint32_t floor = 0;
        std::array<std::uint32_t, 3> under{};
        for (float x = 555.f; x < 635.f; x += 1.f)
            for (float y = -855.f; y < -758.f; y += 1.f)
            {
                if (!InRoom(room, { x, y }, 0.f))
                    continue;
                ++floor;
                std::uint32_t in = 0;
                for (std::size_t s = 0; s < 3; ++s)
                    if (InSector({ kHim, kSectorBearing[s] }, { x, y }))
                    {
                        ++under[s];
                        ++in;
                    }
                CHECK(in >= 1 && in <= 3);      // the three cover it (more than one: an edge, his own spot)
            }
        std::printf("geddon floor: %u sq yd; under lava %u%% west, %u%% south, %u%% north\n", floor,
            under[0] * 100 / floor, under[1] * 100 / floor, under[2] * 100 / floor);
        for (std::uint32_t const n : under)
            CHECK(n * 100 / floor >= 20 && n * 100 / floor <= 45);

        Sector const west{ { 0.f, 0.f }, DungeonKit::kPi / 2.f };
        CHECK(InSector(west, { 0.f, 10.f }) && !InSector(west, { 0.f, -10.f }) && !InSector(west, { 10.f, 0.f }));
        CHECK(InSector(west, { 10.f, 5.5f }, 2.f) && !InSector(west, { 10.f, 5.f }));
        CHECK(!InSector(west, { 20.f, 5.f }, 2.f));

        for (std::size_t s = 0; s < 3; ++s)
        {
            Sector const sector{ kHim, kSectorBearing[s] };
            std::vector<Tile> const tiles = TilesOf(sector, room);
            CHECK(tiles.size() >= 2);
            for (Tile const& t : tiles)
                CHECK(InSector(sector, t.at));
        }
        CHECK(WaveLength(room, kHim) > 45.f && WaveLength(room, kHim) < 60.f);
        // The warning reaches the whole height of the room.
        CHECK(Tune::kWaveZYd >= room.ZMax() - room.ZMin());
    }

    void TestWalk()
    {
        float const yd = WalkYards({ kBossSpots[kSlot].x, kBossSpots[kSlot].y });
        std::printf("geddon walk: %.0f yd, %.0f s\n", yd, yd / Tune::kWalkSpeed);
        CHECK(yd > 240.f && yd < 260.f);
        CHECK(yd / Tune::kWalkSpeed * 1000.f + 6000.f < Tune::kWalkMaxMs);      // 6 s for the turns at the points
        CHECK(ArenaFor(SLOT_SHAZZRAH).Contains(kSettle.XY(), kSettle.z));
        CHECK(ArenaFor(RoomSlot(false)).Contains({ kBossSpots[kSlot].x, kBossSpots[kSlot].y }, kBossSpots[kSlot].z));
        CHECK(RoomSlot(true) == SLOT_SHAZZRAH);
        // 10 yd north of the Rune of Mazj.
        Vec2 const rune = kRunes[BRAND_MAZJ].at.XY();
        CHECK(std::fabs(DungeonKit::Distance(rune, kHim) - 10.f) < 0.5f && kHim.x > rune.x);
    }

    // ---- the bots' lines, a whole fight ----

    struct Bot
    {
        Duty duty = Duty::Melee;
        bool tank = false;
        Vec2 at;
        std::uint32_t scorchedUntil = 0;
        int carries = -1;
        int catches = -1;
    };

    struct Line
    {
        std::uint32_t due = 0;
        int carrier = -1;
        int catcher = -1;
        Vec2 hold;
        std::optional<Vec2> pad;
        std::optional<Vec2> before;
    };

    struct Result
    {
        std::uint32_t blasts = 0;
        std::uint32_t caught = 0;       // the bomb went where the plan sent it
        std::uint32_t other = 0;        // to somebody else within 40 yd
        std::uint32_t stray = 0;
        std::uint32_t hits = 0;         // players hit who were no carrier
        std::array<std::uint32_t, 5> hitsAt{};      // by how many bombs were up (1 to 4 or more a wave)
        std::uint32_t noPad = 0;
        std::uint32_t staff = 0;        // the most different carriers one bomb had
    };

    // Everyone moves at a run from plan to plan and is where the plan wants them when they can be; the rest of the raid
    // stands as near to him as the rings allow. He steps a few yards after every Inferno.
    Result Fight(std::uint32_t players, bool heroic, std::uint32_t seed, std::uint32_t endMs)
    {
        Result out;
        Arena const room = ArenaFor(SLOT_SHAZZRAH);
        std::vector<Bot> bots(players);
        std::uint32_t const tanks = players / 10;
        std::uint32_t const healers = players / 5;
        for (std::uint32_t i = 0; i < players; ++i)
        {
            Bot& b = bots[i];
            b.tank = i == 0;
            b.duty = i < tanks ? Duty::OffTank : i < tanks + healers ? Duty::Healer
                : i % 2 ? Duty::Ranged : Duty::Melee;
            b.at = DungeonKit::Advance(kHim, float(i), b.duty == Duty::Melee || i < tanks ? 4.f : 12.f);
        }
        Vec2 him = kHim;
        std::vector<Line> lines;
        std::uint32_t sector = kNoSector;
        std::optional<Sector> lava;
        std::uint32_t lavaUntil = 0;
        auto const rand = [&seed](std::uint32_t n)
        {
            seed = seed * 1103515245u + 12345u;
            return (seed >> 16) % std::max<std::uint32_t>(1, n);
        };

        auto const floorFor = [&](std::size_t self)
        {
            Floor f;
            f.boss = him;
            f.lava = lava;
            for (std::size_t i = 0; i < lines.size(); ++i)
                if (i != self)
                {
                    f.carriers.push_back(lines[i].hold);
                    if (lines[i].pad)
                        f.catches.push_back(*lines[i].pad);
                }
            return f;
        };
        auto const plan = [&](std::size_t i, std::uint32_t now, bool moveCarrier)
        {
            Line& l = lines[i];
            Floor const f = floorFor(i);
            std::uint32_t const fuse = l.due - now;
            Bot& carrier = bots[std::size_t(l.carrier)];
            l.hold = carrier.at;
            if (moveCarrier)
                if (std::optional<Pad> const p = CarryPad(room, f, carrier.at,
                    Tune::kBotSpeed * float(fuse - 1000) / 1000.f))
                    l.hold = p->at;
            std::optional<Pad> const pad = CatchPad(room, f, l.hold, l.before);
            l.pad = pad ? std::optional<Vec2>(pad->at) : std::nullopt;
            if (l.catcher >= 0)
                bots[std::size_t(l.catcher)].catches = -1;
            l.catcher = -1;
            if (!pad)
            {
                ++out.noPad;
                return;
            }
            std::vector<CatchCandidate> all;
            for (Bot const& b : bots)
                all.push_back({ b.duty, b.scorchedUntil > now ? b.scorchedUntil - now : 0,
                    b.carries >= 0 || b.catches >= 0, b.tank, DungeonKit::Distance(b.at, pad->at) });
            if (std::optional<std::size_t> const who = PickCatcher(all, fuse))
            {
                l.catcher = int(*who);
                bots[*who].catches = int(i);
            }
        };
        std::vector<std::set<int>> staff;

        auto const settle = [&](std::uint32_t ms)
        {
            float const reach = Tune::kBotSpeed * float(ms) / 1000.f;
            auto const walk = [reach](Bot& b, Vec2 to)
            {
                float const yd = DungeonKit::Distance(b.at, to);
                b.at = yd <= reach ? to : DungeonKit::Advance(b.at, DungeonKit::BearingTo(b.at, to), reach);
            };
            for (Bot& b : bots)
            {
                if (b.carries >= 0)
                    walk(b, lines[std::size_t(b.carries)].hold);
                else if (b.catches >= 0 && lines[std::size_t(b.catches)].pad)
                    walk(b, *lines[std::size_t(b.catches)].pad);
                else if (!b.tank)
                {
                    // The nearest dry spot to him outside every ring, else outside every Explosion.
                    float const keep = lines.size() > 2 ? Tune::kKeepClearTightYd : Tune::kKeepClearYd;
                    float const home = b.duty == Duty::Melee || b.duty == Duty::OffTank ? 4.f : 12.f;
                    std::optional<Vec2> best;
                    float bestCost = 0.f;
                    for (std::uint32_t ring = 0; ring < 14; ++ring)
                        for (std::uint32_t k = 0; k < 24; ++k)
                        {
                            Vec2 const p = DungeonKit::Advance(him, DungeonKit::kTwoPi * float(k) / 24.f,
                                home + 3.f * float(ring));
                            if (!InRoom(room, p, 1.f) || (lava && InSector(*lava, p, 1.f)))
                                continue;
                            float cost = 3.f * float(ring) + 0.05f * DungeonKit::Distance(b.at, p);
                            for (Line const& l : lines)
                            {
                                float const yd = DungeonKit::Distance(l.hold, p);
                                cost += yd < Tune::kBombYd + 1.f ? 1000.f : yd < keep ? 200.f : 0.f;
                            }
                            if (!best || cost < bestCost)
                            {
                                best = p;
                                bestCost = cost;
                            }
                        }
                    if (best)
                        walk(b, *best);
                }
            }
        };

        for (std::uint32_t t = kStep; t <= endMs; t += kStep)
        {
            settle(kStep);
            if (lava && t >= lavaUntil)
                lava.reset();
            if (heroic && Strikes(t - kStep, t, Tune::kWaveAtMs, Tune::kLoopMs))
            {
                sector = NextSector(sector, rand(2));
                lava = Sector{ him, kSectorBearing[sector] };
                lavaUntil = t + Tune::kWaveWarnMs + Tune::kWaveFloodMs;
                for (std::size_t i = 0; i < lines.size(); ++i)
                {
                    WaveMove const move = AfterWarning(*lava, t, lines[i].due, lines[i].hold, lines[i].pad);
                    if (move == WaveMove::None)
                        continue;
                    if (lines[i].before && InSector(*lava, *lines[i].before, 1.f))
                        lines[i].before.reset();
                    plan(i, t, move == WaveMove::Both);
                }
            }
            if (t % Tune::kLoopMs == 0)
            {
                Vec2 const to = DungeonKit::Advance(him, float(rand(628)) / 100.f, 6.f);
                if (InRoom(room, to, 15.f))
                    him = to;
            }
            for (NewBomb const& b : NewBombs(t - kStep, t, PerWave(players), WaveStep(players)))
            {
                std::vector<JumpCandidate> all;
                for (Bot const& bot : bots)
                    all.push_back({ 0.f, bot.scorchedUntil > t, bot.carries >= 0, bot.tank, false });
                std::optional<std::size_t> const who = PickStray(all, rand);
                CHECK(who.has_value());
                if (!who)
                    continue;
                std::vector<std::uint32_t> due;
                for (Line const& l : lines)
                    due.push_back(l.due);
                Line l;
                l.due = FreeSecond(b.at + Tune::kFuseMs, due);
                l.carrier = int(*who);
                lines.push_back(l);
                staff.push_back({ int(*who) });
                if (bots[*who].catches >= 0)
                    lines[std::size_t(bots[*who].catches)].catcher = -1;
                bots[*who].catches = -1;
                bots[*who].carries = int(lines.size()) - 1;
                plan(lines.size() - 1, t, true);
            }
            for (std::size_t i = 0; i < lines.size(); ++i)
            {
                Line& l = lines[i];
                if (t < l.due)
                    continue;
                ++out.blasts;
                Bot& old = bots[std::size_t(l.carrier)];
                Vec2 const at = old.at;
                std::uint32_t const up = std::min<std::uint32_t>(4,
                    std::uint32_t((lines.size() + PerWave(players) - 1) / PerWave(players)));
                std::vector<JumpCandidate> all;
                for (std::size_t k = 0; k < bots.size(); ++k)
                {
                    float const yd = DungeonKit::Distance(at, bots[k].at);
                    if (int(k) != l.carrier && yd <= Tune::kBombYd)
                    {
                        ++out.hits;
                        ++out.hitsAt[up];
                    }
                    all.push_back({ yd, int(k) == l.carrier || bots[k].scorchedUntil > t, bots[k].carries >= 0,
                        bots[k].tank, false });
                }
                old.carries = -1;
                old.scorchedUntil = t + Tune::kScorchedMs;
                std::optional<std::size_t> next = PickNearest(all);
                bool const reached = next.has_value();
                if (reached)
                    int(*next) == l.catcher ? ++out.caught : ++out.other;
                else
                {
                    ++out.stray;
                    next = PickStray(all, rand);
                }
                if (l.catcher >= 0)
                    bots[std::size_t(l.catcher)].catches = -1;
                l.catcher = -1;
                if (!next)
                    continue;
                if (bots[*next].catches >= 0)
                    lines[std::size_t(bots[*next].catches)].catcher = -1;
                bots[*next].catches = -1;
                bots[*next].carries = int(i);
                l.carrier = int(*next);
                l.before = at;
                std::vector<std::uint32_t> due;
                for (std::size_t k = 0; k < lines.size(); ++k)
                    if (k != i)
                        due.push_back(lines[k].due);
                l.due = FreeSecond(l.due + (reached ? Tune::kFuseMs : Tune::kArrivalFuseMs), due);
                staff[i].insert(int(*next));
                plan(i, t, !reached || (lava && InSector(*lava, bots[*next].at, 1.f)));
            }
        }
        for (std::set<int> const& s : staff)
            out.staff = std::max(out.staff, std::uint32_t(s.size()));
        return out;
    }

    void TestLines()
    {
        struct Case
        {
            std::uint32_t players;
            bool heroic;
            std::uint32_t caughtPct;    // at least: below it the planning got worse, it is no rule of the fight
            std::uint32_t strayPct;     // at most
        };
        for (Case const& c : { Case{ 20, false, 90, 1 }, Case{ 20, true, 70, 4 }, Case{ 40, false, 55, 4 },
            Case{ 40, true, 35, 6 } })
        {
            std::uint32_t constexpr kSeeds = 4;
            Result r;
            for (std::uint32_t seed = 1; seed <= kSeeds; ++seed)
            {
                Result const one = Fight(c.players, c.heroic, seed * 7919, 285000);
                r.blasts += one.blasts;
                r.caught += one.caught;
                r.other += one.other;
                r.stray += one.stray;
                r.hits += one.hits;
                for (std::size_t i = 0; i < r.hitsAt.size(); ++i)
                    r.hitsAt[i] += one.hitsAt[i];
                r.noPad += one.noPad;
                r.staff = std::max(r.staff, one.staff);
            }
            std::printf("geddon lines %u %s, %u fights: %u explosions, %u caught, %u by another, %u astray, %u hits "
                "(%u/%u/%u/%u with 1/2/3/4 waves up), %u with no pad, %u carriers on one bomb\n", c.players,
                c.heroic ? "heroic" : "normal", kSeeds, r.blasts, r.caught, r.other, r.stray, r.hits, r.hitsAt[1],
                r.hitsAt[2], r.hitsAt[3], r.hitsAt[4], r.noPad, r.staff);
            CHECK(r.blasts >= kSeeds * (c.players == 40 ? 150u : 75u));
            CHECK(r.caught * 100 >= r.blasts * c.caughtPct);
            CHECK(r.stray * 100 <= r.blasts * c.strayPct);
        }
    }

    void TestBudget()
    {
        // Heroic at 40, the fifth wave up, a mistake bomb on everyone else, every brand but his own.
        std::uint32_t const bombs = BombsBy(320000, 2);
        CHECK(bombs == 10);
        std::uint32_t const brands = MoltenCoreKit::PeakBrandMechanics(8);
        std::uint32_t const peak = PeakMechanics(bombs, 40 - bombs) + brands;
        std::printf("geddon registry: %u mechanics at most at 40 (brands %u) of 256\n", peak, brands);
        CHECK(peak <= 160);
    }

    void TestBrandBeats()
    {
        CHECK((BrandsAgainst(kSlot, kBrandMaskAll) & BrandBit(BRAND_ZETH)) == 0);
        // The clocks of 40 players' eight bombs: some second of every fuse is free of all but the last 3 s of one.
        for (std::uint32_t const per : { 1u, 2u })
        {
            MoltenCoreKit::BrandSchedule beats;
            beats.Start({}, 0, 0x3F, BRAND_NONE);
            std::uint32_t fired = 0;
            std::uint32_t forced = 0;
            std::uint32_t inInferno = 0;
            std::uint32_t maxWait = 0;
            for (std::uint32_t t = kTick; t <= 300000; t += kTick)
            {
                auto const busy = [t, per](std::uint32_t)
                {
                    if (MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGeddon, t))
                        return true;
                    std::uint32_t left = 0;
                    for (NewBomb const& b : NewBombs(0, t, per))
                    {
                        std::uint32_t const l = Tune::kFuseMs - (t - b.at) % Tune::kFuseMs;
                        left = left ? std::min(left, l) : l;
                    }
                    return MoltenCoreKit::EndingSoon(left);
                };
                for (MoltenCoreKit::BrandSchedule::Fired const& f : beats.Update(kTick, busy,
                    [](std::uint32_t) { return false; }))
                {
                    ++fired;
                    maxWait = std::max(maxWait, f.atMs - f.dueMs);
                    forced += busy(f.brand);
                    inInferno += MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGeddon, t);
                }
            }
            std::printf("geddon beats, %u a wave: %u fired, %u forced in (%u in an Inferno), longest wait %u ms\n", per,
                fired, forced, inInferno, maxWait);
            CHECK(fired >= 9);
            CHECK(maxWait <= MoltenCoreKit::kBrandMaxWaitMs);
        }
    }
}

int main()
{
    TestSlot();
    TestNumbers();
    TestClocks();
    TestJump();
    TestTwoBursts();
    TestLava();
    TestWalk();
    TestLines();
    TestBudget();
    TestBrandBeats();
    return Report("mcore_geddon_test");
}
