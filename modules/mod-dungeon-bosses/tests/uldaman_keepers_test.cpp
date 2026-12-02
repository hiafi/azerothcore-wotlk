// Host tests for StoneKeepersLogic.h (Uldaman D8, the Stone Keepers 4857 x4 and the trial controller 301250: SP
// SK0-SK6, rulings 27, 28, 29, 36; s7 #17 A, #26 (j) A; s3.6, s3.8; rules 17, 24, 39; RB-17, RB-20, RB-29, RB-36): the
// spells, texts and tags, the powers by spawn, the ring's measured distances, the heir (nearest, ties to the chain),
// whole trials from each first wake, the powers and cores an heir carries, the one-cast-at-a-time beat, the Boulder's
// split, the Shell's end, the respawn route and the Restless Ring's clocks.
#include "../src/Uldaman/StoneKeepersLogic.h"
#include "check.h"
#include <cmath>
#include <set>
#include <string>
#include <vector>

using namespace UldamanKeepers;
using UldamanRework::kKeeperSpots;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::array<std::optional<Vec2>, kKeeperCount> Sleepers(std::uint8_t deadMask, std::uint32_t awake)
    {
        std::array<std::optional<Vec2>, kKeeperCount> out{};
        for (std::uint32_t i = 0; i < kKeeperCount; ++i)
            if (!(deadMask & (1u << i)) && i != awake)
                out[i] = kKeeperSpots[i].XY();
        return out;
    }

    void TestIds()
    {
        std::set<std::uint32_t> const own{ SPELL_TRIAL_CREDIT, SPELL_TRAMPLE_BAR, SPELL_TRAMPLE_HIT,
            SPELL_TRAMPLE_LOOK, SPELL_FAULT_LINE_BAR, SPELL_FAULT_LINE_HIT, SPELL_FAULT_LINE_LOOK, SPELL_BOULDER_THROW,
            SPELL_BOULDER_SHARE, SPELL_GRANITE_SHELL, SPELL_SHELL_BURST, SPELL_CORE_BURST_HIT, SPELL_CORE_BURST_LOOK,
            SPELL_CORE_FLIGHT, SPELL_INHERITED_CORE, SPELL_INHERITED_CORE_HEROIC };
        CHECK(own.size() == 16);
        for (std::uint32_t id : own)
            CHECK(kSpellsStoneKeepers.Contains(id));
        CHECK(*own.begin() == 215030 && *own.rbegin() == 215046);
        CHECK(SPELL_TRIAL_CREDIT == UldamanRework::SPELL_KEEPERS_CREDIT);
        CHECK(SPELL_STONED_STOCK == 10255 && !kSpellsStoneKeepers.Contains(SPELL_STONED_STOCK));
        // the sleepers' Stoned is the shared copy (F-2e: Archaedas wears it too), never in D8's slice
        CHECK(SPELL_DORMANT == UldamanRework::SPELL_STONED_COPY && SPELL_DORMANT == 214721);
        CHECK(UldamanRework::kSpellsShared.Contains(SPELL_DORMANT) && !kSpellsStoneKeepers.Contains(SPELL_DORMANT));
        CHECK(SPELL_DORMANT != SPELL_STONED_STOCK && SPELL_DORMANT != UldamanRework::kSpellWeakenedCopy);
        // the trial controller is the header's (S0); the pedestal stalker is D8's claim from the spare block
        CHECK(UldamanRework::NPC_TRIAL_CONTROLLER == 301250 && NPC_KEEPER_PEDESTAL == 301251);
        CHECK(UldamanRework::kCreaturesReservation.Contains(NPC_KEEPER_PEDESTAL));
        CHECK(UldamanRework::GO_KEEPERS_CHEST == 301400 && UldamanRework::GO_KEEPERS_CHEST_HEROIC == 301401);
        CHECK(kAltarDataId == 1 && kAltarDataValue == 1);
        CHECK(EMOTE_TRIAL_BEGINS == 0 && EMOTE_CORE == 1 && EMOTE_FAULT_LINE == 2 && EMOTE_BOULDER == 3
            && EMOTE_SHELL == 4 && EMOTE_LAST_KEEPER == 5);
    }

    // STAGE-G1 tag blocks: the Stone Keepers 100-109 (G2 writes row 9 against these).
    void TestTags()
    {
        CHECK(TAG_TRAMPLE == 100 && TAG_FAULT_LINE == 101 && TAG_BOULDER == 102 && TAG_CORE_BURST == 103);
        CHECK(TAG_RESTLESS_TRAMPLE == 104 && TAG_RESTLESS_FAULT_LINE == 105 && TAG_RESTLESS_BOULDER == 106);
        CHECK(TAG_SHELL_HELD == 107);
        std::set<std::uint32_t> seen;
        for (std::uint32_t t : kDrillTags)
        {
            CHECK(t >= kTagBlockFirst && t <= kTagBlockLast);
            CHECK(seen.insert(t).second);
        }
    }

    // s7 #17 A, SP gap 14: Trample south 28368, Fault Line east 27555, Boulder west 27794, Granite Shell north 27554.
    void TestPowersBySpawn()
    {
        CHECK(PowerOf(*UldamanRework::KeeperIndexOf(28368)) == Power::Trample);
        CHECK(PowerOf(*UldamanRework::KeeperIndexOf(27555)) == Power::FaultLine);
        CHECK(PowerOf(*UldamanRework::KeeperIndexOf(27794)) == Power::Boulder);
        CHECK(PowerOf(*UldamanRework::KeeperIndexOf(27554)) == Power::Shell);
        std::set<Power> all;
        for (std::uint32_t i = 0; i < kKeeperCount; ++i)
            all.insert(PowerOf(i));
        CHECK(all.size() == kPowerCount);
        CHECK(std::string(PowerName(Power::FaultLine)) == "fault-line");
        // the compass by the header's spots: north has the largest x, west the largest y (+y is west)
        CHECK(kKeeperSpots[0].x > kKeeperSpots[1].x && kKeeperSpots[0].x > kKeeperSpots[2].x
            && kKeeperSpots[0].x > kKeeperSpots[3].x);
        CHECK(kKeeperSpots[2].y > kKeeperSpots[0].y && kKeeperSpots[2].y > kKeeperSpots[1].y);
        CHECK(kKeeperSpots[3].x < kKeeperSpots[1].x && kKeeperSpots[1].y < kKeeperSpots[3].y);
    }

    // NAVMESH 8: neighbors 19.9 to 20.1 yd, opposite 28.1 to 28.5, each 13.7 to 14.4 from the altar.
    void TestRing()
    {
        Vec2 const altar = UldamanRework::kAltarKeepersSpot.XY();
        for (std::uint32_t i = 0; i < kKeeperCount; ++i)
        {
            float const out = DungeonKit::Distance(altar, kKeeperSpots[i].XY());
            CHECK(out >= 13.6f && out <= 14.5f);
            CHECK(Near(kKeeperSpots[i].z, UldamanRework::kKeepersFloorZ, 0.05f));
        }
        // neighbors by compass: north-east, north-west, south-east, south-west; opposite north-south, east-west
        auto d = [](std::uint32_t a, std::uint32_t b) { return DungeonKit::Distance(kKeeperSpots[a].XY(),
            kKeeperSpots[b].XY()); };
        for (auto [a, b] : { std::pair{ 0u, 1u }, std::pair{ 0u, 2u }, std::pair{ 3u, 1u }, std::pair{ 3u, 2u } })
            CHECK(d(a, b) >= 19.8f && d(a, b) <= 20.2f);
        CHECK(d(0, 3) >= 28.0f && d(0, 3) <= 28.6f);
        CHECK(d(1, 2) >= 28.0f && d(1, 2) <= 28.6f);
    }

    // The stock chain 27554 -> 28368 -> 27794 -> 27555 -> 27554.
    void TestChain()
    {
        std::uint32_t const north = 0;
        std::uint32_t const east = 1;
        std::uint32_t const west = 2;
        std::uint32_t const south = 3;
        CHECK(ChainSteps(north, south) == 1 && ChainSteps(north, west) == 2 && ChainSteps(north, east) == 3);
        CHECK(ChainSteps(south, west) == 1 && ChainSteps(west, east) == 1 && ChainSteps(east, north) == 1);
        CHECK(ChainSteps(east, east) == 0);
        std::array<std::uint32_t, 3> const ring = RingAfter(north);
        CHECK(ring[0] == south && ring[1] == west && ring[2] == east);
        std::array<std::uint32_t, 3> const ring2 = RingAfter(west);
        CHECK(ring2[0] == east && ring2[1] == north && ring2[2] == south);
    }

    // SK0, s7 #17 A: the nearest sleeper to the corpse; a tie within 1 yd to the chain; never the dead, the dying or
    // the awake one.
    void TestHeir()
    {
        // dying at its own pedestal: both neighbors are 19.9-20.1 away (a tie), the chain decides
        for (std::uint32_t dying = 0; dying < kKeeperCount; ++dying)
        {
            std::optional<std::uint32_t> const heir = PickHeir(kKeeperSpots[dying].XY(), Sleepers(0, dying), dying);
            CHECK(heir.has_value());
            if (!heir)
                continue;
            CHECK(*heir != dying);
            // the next in the chain that is a neighbor (never the opposite one)
            CHECK(DungeonKit::Distance(kKeeperSpots[dying].XY(), kKeeperSpots[*heir].XY()) < 21.f);
            for (std::uint32_t other = 0; other < kKeeperCount; ++other)
                if (other != dying && other != *heir
                    && DungeonKit::Distance(kKeeperSpots[dying].XY(), kKeeperSpots[other].XY()) < 21.f)
                    CHECK(ChainSteps(dying, *heir) < ChainSteps(dying, other));
        }
        // dragged next to the west Keeper, the north one dies: west is the heir
        Vec2 const nearWest{ kKeeperSpots[2].x + 3.f, kKeeperSpots[2].y - 2.f };
        CHECK(PickHeir(nearWest, Sleepers(0, 0), 0) == std::optional<std::uint32_t>(2));
        // dragged to the opposite side, the north one dies: the south Keeper (the opposite pedestal) is nearest
        Vec2 const nearSouth{ kKeeperSpots[3].x + 1.f, kKeeperSpots[3].y };
        CHECK(PickHeir(nearSouth, Sleepers(0, 0), 0) == std::optional<std::uint32_t>(3));
        // a 1.5 yd lead is no tie
        Vec2 const mid{ (kKeeperSpots[1].x + kKeeperSpots[2].x) / 2.f, (kKeeperSpots[1].y + kKeeperSpots[2].y) / 2.f };
        Vec2 const towardEast{ mid.x + (kKeeperSpots[1].x - mid.x) * 0.1f, mid.y + (kKeeperSpots[1].y - mid.y) * 0.1f };
        float const lead = DungeonKit::Distance(towardEast, kKeeperSpots[2].XY())
            - DungeonKit::Distance(towardEast, kKeeperSpots[1].XY());
        CHECK(lead > Tune::kHeirTieYd);
        CHECK(PickHeir(towardEast, Sleepers(0b0001, 0), 0) == std::optional<std::uint32_t>(1));
        // the dead never inherit; nothing left
        CHECK(PickHeir(nearWest, Sleepers(0b0100, 0), 0) != std::optional<std::uint32_t>(2));
        CHECK(!PickHeir(nearWest, Sleepers(0b1110, 0), 0).has_value());
        std::array<std::optional<Vec2>, kKeeperCount> none{};
        CHECK(!PickHeir(nearWest, none, 0).has_value());
        CHECK(Tune::kHeirTieYd == 1.f);
    }

    // A whole trial from each first wake, every Keeper dying at its own pedestal (a bot tank holds each where it
    // stands): four deaths, each heir carries one more core and power, the last has all four.
    void TestWholeTrials()
    {
        for (std::uint32_t first = 0; first < kKeeperCount; ++first)
        {
            std::uint8_t dead = 0;
            std::uint32_t awake = first;
            std::vector<std::uint32_t> order{ first };
            for (std::uint32_t death = 1; death < kKeeperCount; ++death)
            {
                CHECK(CoresOf(dead) == death - 1);
                CHECK(CountBits(PowersOf(awake, dead)) == death);
                std::uint8_t const after = std::uint8_t(dead | (1u << awake));
                std::optional<std::uint32_t> const heir = PickHeir(kKeeperSpots[awake].XY(), Sleepers(after, awake),
                    awake);
                CHECK(heir.has_value());
                if (!heir)
                    break;
                CHECK(!TrialComplete(after));
                dead = after;
                awake = *heir;
                order.push_back(awake);
            }
            CHECK(order.size() == kKeeperCount);
            CHECK(std::set<std::uint32_t>(order.begin(), order.end()).size() == kKeeperCount);
            CHECK(PowersOf(awake, dead) == 0x0F);
            CHECK(CoresOf(dead) == 3);
            CHECK(TrialComplete(std::uint8_t(dead | (1u << awake))));
        }
        CHECK(CoresOf(0x0F) == Tune::kMaxCores && CoresOf(0) == 0);
        CHECK(!TrialComplete(0x07) && TrialComplete(0x0F) && TrialComplete(0xFF));
    }

    // The spec's numbers (SP SK1-SK4 Build table; s3.6 health and shells).
    void TestNumbers()
    {
        CHECK(Tune::kTrampleFirstMs == 4000 && Tune::kTrampleEveryMs == 10000 && Tune::kTrampleCastMs == 2000);
        CHECK(Tune::kFaultFirstMs == 6000 && Tune::kFaultEveryMs == 12000 && Tune::kFaultCastMs == 2500);
        CHECK(Tune::kBoulderFirstMs == 8000 && Tune::kBoulderEveryMs == 15000 && Tune::kBoulderFlightMs == 3000);
        CHECK(Tune::kShellFirstMs == 10000 && Tune::kShellEveryMs == 20000 && Tune::kShellHoldMs == 8000);
        CHECK(Tune::kCrackMs == 3000 && Tune::kCoreFlightMs == 3000);
        CHECK(Tune::kTrampleRadiusYd == 8.f && Tune::kCoreBurstRadiusYd == 8.f && Tune::kBoulderRadiusYd == 8.f);
        CHECK(Tune::kFaultLengthYd == 30.f && Tune::kFaultWidthYd == 4.f);
        CHECK(Tune::kTramplePct(false) == 40.f && Tune::kTramplePct(true) == 60.f);
        CHECK(Tune::kFaultPct(false) == 40.f && Tune::kFaultPct(true) == 60.f);
        CHECK(Tune::kCoreBurstPct(false) == 40.f && Tune::kCoreBurstPct(true) == 60.f);
        CHECK(Tune::kShellBurstPct(false) == 25.f && Tune::kShellBurstPct(true) == 35.f);
        CHECK(Tune::kRestlessFirstMs == 7000 && Tune::kRestlessEveryMs == 20000);
        // s3.6: x1.5 normal, x4/3 heroic; the shells by the same factor
        CHECK(UldamanRework::Health::kStoneKeeper(false) == 30008
            && UldamanRework::Health::kStoneKeeper(true) == 100000);
        CHECK(UldamanRework::Health::kGraniteShell(false) == 6000
            && UldamanRework::Health::kGraniteShell(true) == 20000);
        CHECK(std::lround(std::ceil(1524.f * UldamanRework::HealthModifier::kStoneKeeper)) == 30008);
        // every first cast in a wake is staggered: no two powers start together
        std::set<std::uint32_t> firsts(kFirstMs.begin(), kFirstMs.end());
        CHECK(firsts.size() == kPowerCount);
        CHECK(FirstMs(Power::Shell) == 10000 && EveryMs(Power::Boulder) == 15000);
    }

    // SK6, ruling 29: the heir's Trample and Fault Line hit 15% harder per core on heroic; the spec's highest hit is
    // 60% x 1.45 = 87%.
    void TestHeirHits()
    {
        CHECK(Near(HeirHitPct(60.f, 3, true), 87.f));
        CHECK(Near(HeirHitPct(60.f, 1, true), 69.f));
        CHECK(Near(HeirHitPct(60.f, 0, true), 60.f));
        CHECK(Near(HeirHitPct(40.f, 3, false), 40.f));
        CHECK(Tune::kCorePctPerStack == 15.f && Tune::kMaxCores == 3);
    }

    // One cast at a time: the longest due first, ties in power order; nothing not due; RB-17.
    void TestBeat()
    {
        std::array<std::uint32_t, kPowerCount> due{ { 4000, 6000, 8000, 10000 } };
        CHECK(!NextPower(0x0F, due, 3999).has_value());
        CHECK(NextPower(0x0F, due, 4000) == std::optional<Power>(Power::Trample));
        CHECK(NextPower(0x0F, due, 9000) == std::optional<Power>(Power::Trample));
        CHECK(NextPower(PowerBit(Power::Boulder) | PowerBit(Power::Shell), due, 12000)
            == std::optional<Power>(Power::Boulder));
        CHECK(!NextPower(0, due, 99999).has_value());
        std::array<std::uint32_t, kPowerCount> tie{ { 5000, 5000, 5000, 5000 } };
        CHECK(NextPower(PowerBit(Power::Shell) | PowerBit(Power::FaultLine), tie, 5000)
            == std::optional<Power>(Power::FaultLine));
        // RB-17: a beat fired late never starves: at least half a period from now
        CHECK(NextDue(4000, 10000, 4000) == 14000);
        CHECK(NextDue(4000, 10000, 13000) == 18000);
        // a four-power heir over a minute: each power fires, no two in one tick, none starved past one period
        std::array<std::uint32_t, kPowerCount> clock{};
        for (std::size_t i = 0; i < kPowerCount; ++i)
            clock[i] = kFirstMs[i];
        std::array<std::uint32_t, kPowerCount> fired{};
        std::array<std::uint32_t, kPowerCount> last{};
        std::uint32_t busyUntil = 0;
        for (std::uint32_t now = 0; now <= 60000; now += 100)
        {
            if (now < busyUntil)
                continue;
            std::optional<Power> const p = NextPower(0x0F, clock, now);
            if (!p)
                continue;
            std::size_t const i = std::size_t(*p);
            if (fired[i])
                CHECK(now - last[i] <= EveryMs(*p) + Tune::kFaultCastMs + 100);
            ++fired[i];
            last[i] = now;
            clock[i] = NextDue(clock[i], EveryMs(*p), now);
            busyUntil = now + (*p == Power::Trample ? Tune::kTrampleCastMs
                : *p == Power::FaultLine ? Tune::kFaultCastMs : 0);
        }
        for (std::uint32_t n : fired)
            CHECK(n >= 3);
    }

    // SK3: five share 20%, three 33%, alone 75% on normal (the ceiling); heroic 140% split, alone 140%.
    void TestBoulder()
    {
        CHECK(Near(BoulderSharePct(5, false), 20.f));
        CHECK(Near(BoulderSharePct(3, false), 33.33f));
        CHECK(Near(BoulderSharePct(2, false), 50.f));
        CHECK(Near(BoulderSharePct(1, false), 75.f));
        CHECK(Near(BoulderSharePct(0, false), 75.f));
        CHECK(Near(BoulderSharePct(1, true), 140.f));
        CHECK(Near(BoulderSharePct(2, true), 70.f));
        CHECK(Near(BoulderSharePct(5, true), 28.f));
        CHECK(Near(BoulderSharePct(0, true), 140.f));
        // the look leaves so it lands at 3 s: 12 yd/s, a target 24 yd away leaves at 1 s, 40 yd at once
        CHECK(BoulderLaunchDelayMs(24.f) == 1000);
        CHECK(BoulderLaunchDelayMs(0.f) == Tune::kBoulderFlightMs);
        CHECK(BoulderLaunchDelayMs(40.f) == 0);
        // RB-36, rule 39: inside by the Stack's radius and floor; Archaedas's floor 25.2 yd below is never inside
        Vec2 const c{ 100.f, 270.f };
        CHECK(InCircle(c, -26.45f, Vec2{ 107.9f, 270.f }, -26.4f, Tune::kBoulderRadiusYd));
        CHECK(!InCircle(c, -26.45f, Vec2{ 108.1f, 270.f }, -26.4f, Tune::kBoulderRadiusYd));
        CHECK(!InCircle(c, -26.45f, Vec2{ 100.f, 270.f }, -51.7f, Tune::kBoulderRadiusYd));
    }

    void TestShell()
    {
        CHECK(ShellState(true, 1000, 1000) == ShellEnd::Holding);
        CHECK(ShellState(true, 1000, 8999) == ShellEnd::Holding);
        CHECK(ShellState(true, 1000, 9000) == ShellEnd::Held);
        CHECK(ShellState(false, 1000, 2000) == ShellEnd::Broken);
        CHECK(ShellState(false, 1000, 9000) == ShellEnd::Broken);
    }

    // RB-20 / RB-30: a dead object respawns in place; one that left the map comes back by spawn id.
    void TestRespawnRoute()
    {
        CHECK(RouteFor(true, true) == RespawnRoute::None);
        CHECK(RouteFor(true, false) == RespawnRoute::Object);
        CHECK(RouteFor(false, false) == RespawnRoute::SpawnId);
        CHECK(RouteFor(false, true) == RespawnRoute::SpawnId);
    }

    // SK5 (heroic, rulings 28, 29): three restless pedestals every 20 s for the whole trial, first at 7 s, staggered;
    // the dying Keeper's pedestal takes over its heir's clock.
    void TestRestlessRing()
    {
        for (std::uint32_t first = 0; first < kKeeperCount; ++first)
        {
            RingClocks c = StartRing(first);
            CHECK(!c.on[first]);
            CHECK(RingCount(c) == 3);
            std::set<std::uint32_t> starts;
            for (std::uint32_t i = 0; i < kKeeperCount; ++i)
                if (c.on[i])
                    starts.insert(c.at[i]);
            CHECK(starts == std::set<std::uint32_t>({ 7000, 13000, 19000 }));
            // the Keeper next in the chain casts first
            CHECK(c.at[RingAfter(first)[0]] == Tune::kRestlessFirstMs);
            // a whole trial (each dying at its pedestal): always three on, never the awake one or the heir
            std::uint8_t dead = 0;
            std::uint32_t awake = first;
            for (std::uint32_t death = 1; death < kKeeperCount; ++death)
            {
                std::uint8_t const after = std::uint8_t(dead | (1u << awake));
                std::optional<std::uint32_t> const heir = PickHeir(kKeeperSpots[awake].XY(), Sleepers(after, awake),
                    awake);
                CHECK(heir.has_value());
                if (!heir)
                    break;
                std::uint32_t const heirClock = c.at[*heir];
                HandOverRing(c, awake, *heir);
                CHECK(c.on[awake] && !c.on[*heir] && c.at[awake] == heirClock);
                CHECK(RingCount(c) == 3);
                dead = after;
                awake = *heir;
            }
        }
    }
}

int main()
{
    TestIds();
    TestTags();
    TestPowersBySpawn();
    TestRing();
    TestChain();
    TestHeir();
    TestWholeTrials();
    TestNumbers();
    TestHeirHits();
    TestBeat();
    TestBoulder();
    TestShell();
    TestRespawnRoute();
    TestRestlessRing();
    return Report("uldaman_keepers_test");
}
