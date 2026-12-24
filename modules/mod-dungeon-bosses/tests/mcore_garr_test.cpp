// Host tests for GarrLogic.h (D4, Garr): the clocks, one call's life, the numbers, the spots on his floor, the kite in
// one dimension, the registry's budget and the brand beats against his busy window.
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/GarrLogic.h"
#include "../src/MoltenCore/SpawnedAddsLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace McGarr;

namespace
{
    constexpr std::uint32_t kTick = 100;
    constexpr Vec2 kHome{ 691.018f, -498.387f };        // creature 56609, live
    constexpr float kHomeZ = -214.266f;
    constexpr Vec2 kPack{ Tune::kPackX, Tune::kPackY };
    constexpr float kWanderYd = 10.f;                   // his idle wander, live

    void TestSlot()
    {
        CHECK(kSlot == SLOT_GARR);
        CHECK(kBossEntries[kSlot] == NPC_GARR);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        for (std::uint32_t id = SPELL_CALLED; id <= SPELL_PULSE_LOOK; ++id)
            CHECK(kSpellsGarr.Contains(id));

        std::set<std::uint32_t> tags;
        for (std::uint32_t const tag : { TAG_ERUPTION_TANK, TAG_MASSIVE, TAG_PULSE, TAG_PACK_HOLD, TAG_BOSS_HOLD,
            TAG_KITE, TAG_ERUPTION })
        {
            CHECK(kDrillTagsGarr.Contains(tag));
            CHECK(tags.insert(tag).second);
        }

        CHECK(std::set<std::uint32_t>(kFireswornSpawns.begin(), kFireswornSpawns.end()).size() == 8);
    }

    void TestBeats()
    {
        CHECK(CallsBy(0) == 0 && CallsBy(9999) == 0 && CallsBy(10000) == 1);
        CHECK(CallsBy(54999) == 1 && CallsBy(55000) == 2 && CallsBy(325000) == 8 && CallsBy(370000) == 9);
        CHECK(!Beat(0, 9999, Tune::kPulseEveryMs) && Beat(9999, 10000, Tune::kPulseEveryMs));
        CHECK(!Beat(10000, 10100, Tune::kPulseEveryMs));
        CHECK(Beat(14900, 15000, Tune::kShacklesEveryMs));
        // A call is over (fuse, or a kill at its very end and the kneel) before the next is due.
        CHECK(Tune::kFuseMs + Tune::kKneelMs + Tune::kKneelSlackMs < Tune::kCallEveryMs);
    }

    void TestCall()
    {
        CallClock c;
        CHECK(!c.Active() && !c.Touch() && !c.Kill());

        // Never touched, never killed: it channels at 25 s and bursts at 30.
        c.Start();
        std::uint32_t fuse = 0;
        std::uint32_t massive = 0;
        for (std::uint32_t t = kTick; t <= 40000; t += kTick)
            switch (c.Update(kTick))
            {
                case CallClock::Event::Fuse:
                    fuse = t;
                    CHECK(c.Step() == CallStep::Channel);
                    break;
                case CallClock::Event::Massive:
                    massive = t;
                    break;
                case CallClock::Event::None:
                    break;
            }
        CHECK(fuse == 25000 && massive == 30000 && !c.Active());

        // Touched at 8 s: it bursts at 13.
        c.Start();
        for (std::uint32_t t = 0; t < 8000; t += kTick)
            CHECK(c.Update(kTick) == CallClock::Event::None);
        CHECK(c.Touch() && !c.Touch());
        for (std::uint32_t t = kTick; t < 5000; t += kTick)
            CHECK(c.Update(kTick) == CallClock::Event::None);
        CHECK(c.Update(kTick) == CallClock::Event::Massive);

        // Killed in the channel: no Massive ever comes.
        c.Start();
        c.Update(3000);
        c.Touch();
        c.Update(4900);
        CHECK(c.Kill() && !c.Kill() && c.Step() == CallStep::Kneel && c.Active());
        CHECK(c.Update(60000) == CallClock::Event::None);
        c.Stop();
        CHECK(!c.Active());
    }

    void TestNumbers()
    {
        CHECK(FireswornHealth(false, 20) == 300000 && FireswornHealth(true, 40) == 680000);
        CHECK(MarchSpeed(false, 10) == 2.5f && MarchSpeed(true, 0) == 2.5f);
        CHECK(std::fabs(MarchSpeed(true, 10) - 5.f) < 0.001f);
        // Slower than any walk of his tank's.
        CHECK(MarchSpeed(true, Tune::kFrenzyMax) < 7.f);
        CHECK(Tune::kCallFirstMs + (Tune::kCrackedCeiling - 1) * Tune::kCallEveryMs == 865000);
        CHECK(BusyWithCall(CallStep::March, 5.f) && !BusyWithCall(CallStep::March, 5.1f));
        CHECK(BusyWithCall(CallStep::Channel, 30.f) && BusyWithCall(CallStep::Kneel, 30.f));
        CHECK(!BusyWithCall(CallStep::None, 0.f));
    }

    void TestForecast()
    {
        // At the design pace it says the 20 s, stretched; near its fuse, no more than the fuse leaves.
        CHECK(std::fabs(KillForecast(0.f, 1.f) - 24.f) < 0.01f);
        CHECK(std::fabs(KillForecast(10.f, 0.5f) - 12.f) < 0.01f);
        CHECK(KillForecast(10.f, 0.f) == 0.f);
        CHECK(KillForecast(24.f, 0.9f) <= 1.001f);
        CHECK(KillForecast(5.f, 0.3f) < KillForecast(5.f, 0.7f));
        CHECK(!KiteWalks(false, 12.3f, 2.5f, 20.f) && KiteWalks(false, 12.2f, 2.5f, 20.f));
        CHECK(KiteWalks(true, 14.7f, 2.5f, 20.f) && !KiteWalks(true, 14.8f, 2.5f, 20.f));
        CHECK(!KiteWalks(false, 6.f, 2.5f, 0.f));
    }

    void TestSpots()
    {
        Arena const room = ArenaFor(kSlot);
        auto const ok = [&room](Vec2 at) { return room.Contains(at, kHomeZ); };
        CHECK(ok(kHome) && ok(kPack));
        CHECK(std::fabs(Distance(kHome, kPack) - 12.f) < 0.1f);
        // Pulled anywhere in his 10 yd idle wander he stands too near the pack's spot, never on it: his tank has a
        // place to take him to, in the room, and is there before the first call.
        for (float yd = 0.f; yd <= kWanderYd; yd += 1.f)
            for (int step = 0; step < 72; ++step)
            {
                Vec2 const pulled = Advance(kHome, static_cast<float>(step) * 3.14159265f / 36.f, yd);
                CHECK(Distance(pulled, kPack) >= 1.9f);
                std::optional<Vec2> const at = BossRest(kPack, pulled, kHome, ok);
                bool const well = Distance(pulled, kPack) >= Tune::kBossRestNearYd;
                CHECK(at.has_value() != well);
                if (at)
                    CHECK(ok(*at) && Distance(pulled, *at) / 7.f * 1000.f < float(Tune::kCallFirstMs) / 2.f);
            }
        for (Vec2 const boss : { kPack, Advance(kPack, 1.f, 8.f), Advance(kPack, 3.f, 15.f), Advance(kPack, 4.f, 38.f),
            Advance(kPack, 0.f, 12.f), Advance(kPack, 5.f, 18.f) })
        {
            std::optional<Vec2> const at = BossRest(kPack, boss, kHome, ok);
            CHECK(at.has_value());
            if (at)
            {
                CHECK(ok(*at));
                CHECK(std::fabs(Distance(*at, kPack) - Tune::kBossRestYd) < 0.05f);
            }
        }
        CHECK(!BossRest(kPack, kPack, kHome, [](Vec2) { return false; }));
        // His hold leaves him inside the range that asks for none, or it would never end.
        CHECK(Tune::kBossRestYd - Tune::kBossHoldYd >= Tune::kBossRestNearYd);
        CHECK(Tune::kBossRestYd + Tune::kBossHoldYd <= Tune::kBossRestFarYd);
        CHECK(Tune::kKiteBoundYd < Tune::kFenceYd);
        CHECK(Tune::kHoldRenewMs < Tune::kHoldMs);

        Vec2 const land = KnockLanding(kPack, { kPack.x + 3.f, kPack.y });
        CHECK(std::fabs(land.x - kPack.x - 13.f) < 0.01f && std::fabs(land.y - kPack.y) < 0.01f);
    }

    float EdgeYd(std::vector<Vec2> const& polygon, Vec2 p)
    {
        float best = 1000.f;
        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            Vec2 const a = polygon[i];
            Vec2 const b = polygon[(i + 1) % polygon.size()];
            float const len = Distance(a, b);
            float const u = std::clamp(((p.x - a.x) * (b.x - a.x) + (p.y - a.y) * (b.y - a.y)) / (len * len), 0.f, 1.f);
            best = std::min(best, Distance(p, { a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u }));
        }
        return best;
    }

    // The kite's floor: one polygon, and every point of it in the room and near the pack, wherever the pack stands.
    void TestKiteFloor()
    {
        Arena const room = ArenaFor(kSlot);
        CHECK(room.regions.size() == 1 && room.regions.front().kind == ArenaRegion::Kind::Polygon);
        std::vector<Vec2> const& walls = room.regions.front().polygon;
        // Why: the circle alone leaves the room, from the pack's spot and more so from where HANDOFF 3.7 had it.
        constexpr Vec2 kOldPack{ 713.f, -498.f };
        CHECK(!room.Contains(Advance(kPack, 0.f, Tune::kKiteBoundYd), kHomeZ));
        CHECK(!room.Contains(Advance(kOldPack, 0.f, Tune::kKiteFleeFarYd), kHomeZ));

        // The design's ring is 20 to 35 yd. Its near side lies in the floor all the way round, with room for a leg
        // outside it. The old spot had 0.1 yd to spare in the east.
        auto const nearSide = [&room](Vec2 pack)
        {
            std::vector<Vec2> const floor = KiteFloor(room, pack);
            Arena const kite(ArenaRegion::Polygon(floor, room.regions.front().zMin, room.regions.front().zMax));
            float least = 1000.f;
            for (int deg = 0; deg < 360; ++deg)
            {
                float yd = 0.f;
                while (yd < 40.f && kite.Contains(Advance(pack, float(deg) * 3.14159265f / 180.f, yd + 0.1f), kHomeZ))
                    yd += 0.1f;
                least = std::min(least, yd);
            }
            return least;
        };
        std::printf("garr kite floor: %.1f yd from the pack at its narrowest (%.1f from the old spot)\n",
            nearSide(kPack), nearSide(kOldPack));
        CHECK(Tune::kKiteFleeNearYd == 20.f && nearSide(kPack) > Tune::kKiteFleeNearYd);
        CHECK(nearSide(kPack) > Tune::kBossRestYd && nearSide(kOldPack) < Tune::kBossRestYd);

        for (Vec2 const pack : { kPack, kOldPack, kHome, Vec2{ 720.f, -490.f }, Vec2{ 705.f, -510.f },
            Vec2{ 690.f, -480.f }, Vec2{ 670.f, -520.f }, Vec2{ 731.f, -498.f } })
        {
            std::vector<Vec2> const floor = KiteFloor(room, pack);
            Arena const kite(ArenaRegion::Polygon(floor, room.regions.front().zMin, room.regions.front().zMax));
            CHECK(floor.size() >= 3);
            std::uint32_t cells = 0;
            std::uint32_t bad = 0;
            std::uint32_t lost = 0;
            for (float x = 640.f; x <= 750.f; x += 0.5f)
                for (float y = -550.f; y <= -450.f; y += 0.5f)
                {
                    Vec2 const p{ x, y };
                    bool const in = room.Contains(p, kHomeZ);
                    if (kite.Contains(p, kHomeZ))
                    {
                        ++cells;
                        bad += !in || Distance(p, pack) > Tune::kKiteBoundYd + 0.01f
                            || EdgeYd(walls, p) < Tune::kKiteEdgeYd - 0.8f;     // only at the skipped stub
                    }
                    // And no more is lost than the edge and the circle's 48 chords (and what a stub costs).
                    else
                        lost += in && Distance(p, pack) < Tune::kKiteBoundYd - 0.2f
                            && EdgeYd(walls, p) > Tune::kKiteEdgeYd + 0.8f;
                }
            CHECK(cells > 1000 && bad == 0 && lost == 0);
            for (Vec2 const& corner : floor)
                CHECK(EdgeYd(walls, corner) > 1.f && room.Contains(corner, kHomeZ));
        }

        // A pack nowhere near: the room, never an empty floor (no bounds at all).
        CHECK(KiteFloor(room, { 0.f, 0.f }).size() == walls.size());
    }

    void TestRaise()
    {
        constexpr std::int64_t kNow = 1000000;
        CHECK(NeedOf(true, true, 0, kNow) == AddNeed::None);
        CHECK(NeedOf(true, false, kNow + 7200, kNow) == AddNeed::Raise);
        // The corpse is gone, or a restart loaded the room without it.
        CHECK(NeedOf(false, false, kNow + 6900, kNow) == AddNeed::Force);
        // Forced: its time is now, and the map looks every 5 s. Not asked again.
        for (std::int64_t t = 0; t <= 6; ++t)
            CHECK(NeedOf(false, false, kNow, kNow + t) == AddNeed::None);
        // Never died: its grid is not loaded yet.
        CHECK(NeedOf(false, false, 0, kNow) == AddNeed::None);
    }

    struct Ended
    {
        bool touched = false;
        float gap = 0.f;
        float nearest = 0.f;
    };

    // One call on a line. A model, not the fight: the called one starts `from` yd away and loses its health evenly over
    // `killS`; he gets going `lagS` after his tank is told to and stops half a second after he is told to stop. He
    // backs away at a player's run.
    Ended Kite(float speed, float killS, float from, float lagS)
    {
        constexpr float kStep = 0.25f;
        Ended out;
        float gap = from;
        float nearest = from;
        float told = 0.f;
        float stopped = 10.f;
        bool walking = false;
        bool moving = false;
        for (float t = 0.f; t < killS; t += kStep)
        {
            walking = KiteWalks(walking, gap, speed, KillForecast(t, 1.f - t / killS));
            told = walking ? told + kStep : 0.f;
            stopped = walking ? 0.f : stopped + kStep;
            moving = moving ? stopped < 0.5f : told >= lagS;
            gap += ((moving ? 7.f : 0.f) - speed) * kStep;
            nearest = std::min(nearest, gap);
            if (gap <= Tune::kTouchYd)
            {
                out.touched = true;
                break;
            }
        }
        out.gap = gap;
        out.nearest = nearest;
        return out;
    }

    void TestKite()
    {
        for (float const speed : { 2.5f, 3.f, 3.5f, 4.f, 4.5f, 5.f })
        {
            std::uint32_t runs = 0;
            std::uint32_t touched = 0;
            std::uint32_t far = 0;
            float nearest = 100.f;
            float least = 100.f;
            float most = 0.f;
            for (float killS = 10.f; killS < 25.f; killS += 0.5f)
                for (float const from : { 20.f, 25.f, 30.f })
                {
                    // Killed on its way, before it is near him: the raid was too fast, the kite has no part in it.
                    if (from - speed * killS > Tune::kEruptionYd)
                        continue;

                    Ended const e = Kite(speed, killS, from, 1.6f);
                    ++runs;
                    touched += e.touched;
                    far += !e.touched && e.gap > Tune::kEruptionYd;
                    nearest = std::min(nearest, e.nearest);
                    least = std::min(least, e.gap);
                    most = std::max(most, e.gap);
                }
            std::printf("garr kite model at %.1f yd/s: %u calls, %u touched, %u killed past 15 yd, gap %.1f-%.1f, "
                "nearest %.1f\n", speed, runs, touched, far, least, most, nearest);
            CHECK(runs > 0 && touched == 0);
        }
    }

    // 256 mechanics a map: 40 players, every brand but his own, all eight kneeling at once.
    void TestBudget()
    {
        std::uint32_t const own = PeakMechanics(static_cast<std::uint32_t>(kFireswornSpawns.size()));
        std::uint32_t const brands = MoltenCoreKit::PeakBrandMechanics(8);
        std::printf("garr peak at 40: own %u (one kneeling %u), brands %u\n", own, PeakMechanics(1), brands);
        CHECK(own + brands < 80);
    }

    // Ten minutes of calls. `touchMs` and `killMs` after each call (0: never).
    void Beats(char const* name, std::uint32_t touchMs, std::uint32_t killMs)
    {
        CHECK((BrandsAgainst(kSlot, kBrandMaskAll) & BrandBit(BRAND_BLAZ)) == 0);
        MoltenCoreKit::BrandSchedule beats;
        beats.Start({}, 0, BrandsAgainst(kSlot, kBrandMaskAll), BRAND_NONE);
        CallClock call;
        std::uint32_t kneel = 0;
        std::uint32_t fired = 0;
        std::uint32_t late = 0;
        std::uint32_t forced = 0;
        std::uint32_t maxWait = 0;
        for (std::uint32_t t = kTick; t <= 600000; t += kTick)
        {
            if (CallsBy(t) != CallsBy(t - kTick))
                call.Start();
            else if (call.Active())
            {
                call.Update(kTick);
                if (touchMs && call.AgeMs() >= touchMs)
                    call.Touch();
                if (killMs && call.AgeMs() >= killMs && call.Kill())
                    kneel = 0;
                if (call.Step() == CallStep::Kneel && (kneel += kTick) >= Tune::kKneelMs)
                    call.Stop();
            }
            auto const busy = [&call](std::uint32_t) { return BusyWithCall(call.Step(), 12.f); };
            for (MoltenCoreKit::BrandSchedule::Fired const& f : beats.Update(kTick, busy,
                [](std::uint32_t) { return false; }))
            {
                ++fired;
                late += f.atMs > f.dueMs;
                forced += busy(f.brand);
                maxWait = std::max(maxWait, f.atMs - f.dueMs);
            }
        }
        std::printf("garr beats, %s: %u fired, %u waited, %u forced in, longest wait %u ms\n", name, fired, late,
            forced, maxWait);
        CHECK(fired >= 19);
        CHECK(maxWait <= MoltenCoreKit::kBrandMaxWaitMs);
        CHECK(forced * 4 <= fired);
    }

    void TestBrandBeats()
    {
        Beats("killed at 20 s", 0, 20000);
        Beats("killed at 12 s", 0, 12000);
        Beats("touched at 8 s, bursts", 8000, 0);
        Beats("touched at 8 s, killed at its end", 8000, 12900);
        Beats("fuse", 0, 0);
    }
}

int main()
{
    TestSlot();
    TestBeats();
    TestCall();
    TestNumbers();
    TestForecast();
    TestSpots();
    TestKiteFloor();
    TestRaise();
    TestKite();
    TestBudget();
    TestBrandBeats();
    return Report("mcore_garr_test");
}
