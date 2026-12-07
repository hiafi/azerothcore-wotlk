// Host tests for ThekalLogic.h (Zul'Gurub D4, High Priest Thekal with Lor'Khan and Zath): the ids against
// ZulGurubRework.h, the Blood Oath book (TK1, TK2), the Blessing's turns (TK3, TK17), Shared Blood (TK10), the
// Bladestorm's growth and walk (TK4, ruling 90), the Maul swap (TK16), counts at 10 / 20 / 30 / 40 (rule 11), the
// kill-together floor against the window at bot throughput (rule 20), the hall's spots (section 7 #16 A) and rule 30's
// "when do these beats meet" table. WP-D4 owns this file.
#include "../src/ZulGurub/ThekalLogic.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <cmath>
#include <cstring>

using namespace ZulGurubRework;
using namespace ZgThekal;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    float Dist2d(Spot const& a, Spot const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
    }

    void TestIds()
    {
        CHECK(kSlot == DATA_THEKAL);
        CHECK(kEntry == 14509u);
        CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
        CHECK(kWave == kSlotWave[kSlot]);
        CHECK(kSpellSlice.first == 215700u && kSpellSlice.last == 215769u);
        CHECK(kFirstSpell >= kSpellSlice.first && kLastSpell <= kSpellSlice.last);
        CHECK(kCreatureRange.first == 301435u && kCreatureRange.last == 301444u);
        CHECK(kCreaturesD4.first == kCreatureRange.first && kCreaturesD4H.last == kCreatureRange.last);
        CHECK(kCreaturesD4.last + 1 == kCreaturesD4H.first);
        for (uint32_t e : { uint32_t(NPC_SPIRIT_THEKAL), uint32_t(NPC_SPIRIT_LORKHAN), uint32_t(NPC_SPIRIT_ZATH),
            uint32_t(NPC_ZATH_SHADOW), uint32_t(NPC_SHIRVALLAH_SPIRIT) })
            CHECK(kCreaturesD4.Contains(e));
        CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
        CHECK(kEntryLorkhan == 11347u && kEntryZath == 11348u);
        // The hard mode's slice follows this one.
        CHECK(kSpellsThekalHardMode.first == kSpellSlice.last + 1);
        // Tags in Thekal's block of ZulGurubDrillTags.h (270-289), unique.
        for (std::size_t i = 0; i < kTags.size(); ++i)
        {
            CHECK(kTags[i] >= 270u && kTags[i] <= 289u);
            for (std::size_t j = i + 1; j < kTags.size(); ++j)
                CHECK(kTags[i] != kTags[j]);
        }
        // Text groups after the stock max (Thekal 0-2, zealots 0).
        CHECK(SAY_PULL == 3 && EMOTE_LOST_TO_THE_TIGER == 7);
        CHECK(EMOTE_ZEALOT_RISES == 1 && EMOTE_ZEALOT_BLESSED == 2);
    }

    void TestHealth()
    {
        // Build spec: 80 / 65 / 75 and the tiger 135 (H 92 / 75 / 86 / 155).
        CHECK(HealthPerPlayer(MEMBER_THEKAL, false) == 80000u && HealthPerPlayer(MEMBER_THEKAL, true) == 92000u);
        CHECK(HealthPerPlayer(MEMBER_LORKHAN, false) == 65000u && HealthPerPlayer(MEMBER_LORKHAN, true) == 75000u);
        CHECK(HealthPerPlayer(MEMBER_ZATH, false) == 75000u && HealthPerPlayer(MEMBER_ZATH, true) == 86000u);
        CHECK(TigerHealthPerPlayer(false) == 135000u && TigerHealthPerPlayer(true) == 155000u);
        CHECK(HealthPerPlayer(MEMBER_COUNT, false) == 0u);
        // Section 3.6: 7.10M at 20 normal (80 + 65 + 75 + 135k), 8.16M heroic.
        uint32_t normal = 0;
        uint32_t heroic = 0;
        for (uint8_t m = 0; m < MEMBER_COUNT; ++m)
        {
            normal += DungeonKit::RaidCount::HealthFor(20, HealthPerPlayer(Member(m), false));
            heroic += DungeonKit::RaidCount::HealthFor(20, HealthPerPlayer(Member(m), true));
        }
        normal += DungeonKit::RaidCount::HealthFor(20, TigerHealthPerPlayer(false));
        heroic += DungeonKit::RaidCount::HealthFor(20, TigerHealthPerPlayer(true));
        CHECK(normal == 7100000u);
        CHECK(heroic == 8160000u);
        // Counts at 10 / 20 / 30 / 40 (rule 11): Guardians and heroic strikes 1 per 5, the Smite volley 1 per 5.
        uint32_t const sizes[] = { 10, 20, 30, 40 };
        uint32_t const per5[] = { 2, 4, 6, 8 };
        for (int i = 0; i < 4; ++i)
        {
            CHECK(DungeonKit::RaidCount::Targets(sizes[i], Tune::kGuardiansPer) == per5[i]);
            CHECK(DungeonKit::RaidCount::Targets(sizes[i], Tune::kShadowstrikePerHeroic) == per5[i]);
            CHECK(DungeonKit::RaidCount::Targets(sizes[i], Tune::kSmiteVolleyPer) == per5[i]);
        }
        // The shield, 3,000 a player (H 3,500; GAP-1): 60,000 at 20 (H 70,000), clamped at 10 and 40.
        CHECK(DungeonKit::RaidCount::HealthFor(20, PrayerShieldPerPlayer(false)) == 60000u);
        CHECK(DungeonKit::RaidCount::HealthFor(20, PrayerShieldPerPlayer(true)) == 70000u);
        CHECK(DungeonKit::RaidCount::HealthFor(5, PrayerShieldPerPlayer(false)) == 30000u);
        CHECK(DungeonKit::RaidCount::HealthFor(45, PrayerShieldPerPlayer(false)) == 120000u);
        CHECK(PrayerShieldPerPlayer(true) > PrayerShieldPerPlayer(false));
        // Rule 20 (GAP-1): the bots (half the spec's group: 24,800 / 2 at 20, heroic 26,040 / 2; 12,000 / 2 at 10,
        // 50,400 / 2 at 40) break it and kick inside the 8 s cast with a 1.5 s switch to spare.
        struct Band
        {
            uint32_t players;
            double botDps;
            bool heroic;
        };
        Band const bands[] = { { 10, 6000.0, false }, { 20, 12400.0, false }, { 40, 25200.0, false },
            { 20, 13020.0, true } };
        for (Band const& b : bands)
        {
            double const breakMs = 1000.0 * double(DungeonKit::RaidCount::HealthFor(b.players,
                PrayerShieldPerPlayer(b.heroic))) / b.botDps;
            CHECK(breakMs + 1500.0 < double(Tune::kPrayerCastMs));
        }
        // The spec's 8,000 (160,000 at 20) did not: 12.9 s.
        CHECK(1000.0 * 160000.0 / 12400.0 > double(Tune::kPrayerCastMs));
        // A broken oath: half (H full), never 0.
        CHECK(RiseHealth(1300000, false) == 650000u);
        CHECK(RiseHealth(1300000, true) == 1300000u);
        CHECK(RiseHealth(1, false) == 1u);
    }

    void TestOath()
    {
        OathBook b;
        b.Reset();
        CHECK(!b.AnyDown() && b.LivingCount() == 3);
        // Lor'Khan falls at 30 s: the window opens.
        OathBook::FallResult r = b.Fall(MEMBER_LORKHAN, 30000);
        CHECK(r.accepted && r.windowOpened && !r.allDown);
        CHECK(b.IsDown(MEMBER_LORKHAN) && b.LivingCount() == 2 && b.WindowOpenAt() == 30000);
        // A second hit on a dead one is refused.
        CHECK(!b.Fall(MEMBER_LORKHAN, 31000).accepted);
        // Zath falls at 35 s: the window stays the first fall's.
        r = b.Fall(MEMBER_ZATH, 35000);
        CHECK(r.accepted && !r.windowOpened && !r.allDown && b.WindowOpenAt() == 30000);
        // At 39.999 s nobody rises; at 40 s Lor'Khan does (Thekal still stands).
        std::array<bool, MEMBER_COUNT> due = b.DueRisers(39999);
        CHECK(!due[0] && !due[1] && !due[2]);
        CHECK(b.LeftMs(MEMBER_LORKHAN, 39000) == 1000u);
        due = b.DueRisers(40000);
        CHECK(due[MEMBER_LORKHAN] && !due[MEMBER_ZATH] && !due[MEMBER_THEKAL]);
        CHECK(b.Rise(MEMBER_LORKHAN) == 1u);
        CHECK(!b.IsDown(MEMBER_LORKHAN) && b.BrokenOaths() == 1u);
        // Rising twice does nothing.
        CHECK(b.Rise(MEMBER_LORKHAN) == 1u);
        // Zath rises at 45 s: two stacks; nobody lies dead.
        due = b.DueRisers(45000);
        CHECK(due[MEMBER_ZATH]);
        CHECK(b.Rise(MEMBER_ZATH) == 2u);
        CHECK(!b.AnyDown());
        // All three inside 10 s: the tiger.
        CHECK(b.Fall(MEMBER_THEKAL, 60000).windowOpened);
        CHECK(!b.Fall(MEMBER_ZATH, 64000).allDown);
        r = b.Fall(MEMBER_LORKHAN, 69999);
        CHECK(r.allDown && b.Done() && b.AllDown());
        // Closed: no risers, no more falls, no rises.
        due = b.DueRisers(90000);
        CHECK(!due[0] && !due[1] && !due[2]);
        CHECK(!b.Fall(MEMBER_THEKAL, 90000).accepted);
        CHECK(b.Rise(MEMBER_THEKAL) == 2u);
        b.Reset();
        CHECK(!b.Done() && !b.AnyDown() && b.BrokenOaths() == 0u);
    }

    void TestFury()
    {
        // Normal flat; heroic +10% a whole second, the ceiling above one window's +150%.
        CHECK(FuryDamagePct(false, 0) == 50u && FuryDamagePct(false, 9999) == 50u);
        CHECK(FuryDamagePct(true, 0) == 50u);
        CHECK(FuryDamagePct(true, 999) == 50u);
        CHECK(FuryDamagePct(true, 1000) == 60u);
        CHECK(FuryDamagePct(true, Tune::kDownWindowMs) == 150u);
        CHECK(FuryDamagePct(true, Tune::kDownWindowMs) < Tune::kFuryHeroicCeilingPct);
        CHECK(FuryDamagePct(true, 20000) == 250u);
        CHECK(FuryDamagePct(true, 600000) == Tune::kFuryHeroicCeilingPct);
    }

    void TestBlessing()
    {
        std::array<bool, MEMBER_COUNT> all = { { true, true, true } };
        CHECK(BlessingTarget(0, all) == MEMBER_THEKAL);
        CHECK(BlessingTarget(1, all) == MEMBER_LORKHAN);
        CHECK(BlessingTarget(2, all) == MEMBER_ZATH);
        CHECK(BlessingTarget(3, all) == MEMBER_THEKAL);
        // A member lying dead passes the turn to the next living one.
        std::array<bool, MEMBER_COUNT> noLorkhan = { { true, false, true } };
        CHECK(BlessingTarget(1, noLorkhan) == MEMBER_ZATH);
        std::array<bool, MEMBER_COUNT> onlyThekal = { { true, false, false } };
        CHECK(BlessingTarget(2, onlyThekal) == MEMBER_THEKAL);
        std::array<bool, MEMBER_COUNT> none = { { false, false, false } };
        CHECK(BlessingTarget(0, none) == MEMBER_COUNT);
        // Phase 2: normal is the tiger's every 45 s; heroic keeps 15 s with the spirits on the zealots' turns.
        CHECK(TigerBlessingEveryMs(false) == 45000u && TigerBlessingEveryMs(true) == 15000u);
        CHECK(TigerTurnFor(0) == TigerTurn::Tiger);
        CHECK(TigerTurnFor(1) == TigerTurn::SpiritLorkhan);
        CHECK(TigerTurnFor(2) == TigerTurn::SpiritZath);
        CHECK(TigerTurnFor(3) == TigerTurn::Tiger);
        // TK10 Shared Blood: the highest living bar, never lowered, a dead member ignored.
        std::array<float, MEMBER_COUNT> pcts = { { 40.f, 70.f, 55.f } };
        CHECK(Near(SharedBloodPct(pcts, all, MEMBER_THEKAL), 70.f));
        CHECK(Near(SharedBloodPct(pcts, all, MEMBER_LORKHAN), 70.f));
        CHECK(Near(SharedBloodPct(pcts, noLorkhan, MEMBER_THEKAL), 55.f));
        // The blessing (8 s) ends before the next turn (15 s).
        CHECK(Tune::kBlessingMs < Tune::kBlessingEveryMs);
        // Three Shadowstrike rounds fit inside the blessing.
        CHECK((Tune::kShadowstrikeRounds - 1) * Tune::kShadowstrikeRoundMs + Tune::kShadowstrikeWarnMs
            <= Tune::kBlessingMs);
        // Three blessed Pounces (2 s warning each, 2.5 s apart) fit before the next tiger turn.
        CHECK((Tune::kPounceChain - 1) * Tune::kPounceChainGapMs + Tune::kPounceWarnMs < Tune::kBlessingEveryMs);
    }

    void TestBladestorm()
    {
        CHECK(Near(BladestormRadius(false, 0), 10.f) && Near(BladestormRadius(false, 7999), 10.f));
        CHECK(Near(BladestormRadius(true, 0), 10.f));
        CHECK(Near(BladestormRadius(true, 999), 10.f));
        CHECK(Near(BladestormRadius(true, 1000), 12.f));
        CHECK(Near(BladestormRadius(true, 8000), 26.f));
        // Rule 26: capped at the blessing's end.
        CHECK(Near(BladestormRadius(true, 60000), 26.f));
        CHECK(BladestormWalkPct(false) == 70u && BladestormWalkPct(true) == 30u);
        // Ruling 90: outrunnable. A runner at 7 yd/s against a boss run speed of 2.14286 x 7 = 15 yd/s: the heroic
        // edge comes on at 4.5 + 2 = 6.5 yd/s.
        float const bossRun = 2.14286f * 7.f;
        CHECK(BladestormEdgeSpeed(true, bossRun) < 7.f);
        // Normal walks at 70% (10.5 yd/s) with a fixed 10 yd circle: dodged sideways, not outrun.
        CHECK(BladestormEdgeSpeed(false, bossRun) > 7.f);
        // NM 4: from the east tank spot the farthest floor (the corridor's far end) is beyond 26 yd.
        Spot const corridorEnd{ -11740.f, -1940.f, 58.5f };
        CHECK(Dist2d(kThekalTankSpot, corridorEnd) > 26.f + 10.f);
    }

    void TestMaulAndShield()
    {
        // Every second Maul on the same tank trades, whatever other stacks that tank took (R-PRI-B m1).
        MaulHolderCount count;
        CHECK(!count.Maul(1) && count.Maul(1));
        CHECK(!count.Maul(2) && count.Maul(2));     // the other tank: 1, 2 of his own
        CHECK(!count.Maul(1) && !count.Maul(2) && count.Maul(2));     // a taunt that did not take: restart on 2
        CHECK(!count.Maul(1) && count.Maul(1) && !count.Maul(1));
        CHECK(!ShieldAtHalf(80001, 160000) && ShieldAtHalf(80000, 160000) && ShieldAtHalf(0, 160000));
        CHECK(!ShieldAtHalf(0, 0));
        CHECK(Near(ShadowstrikePct(false), 70.f) && Near(ShadowstrikePct(true), 90.f));
    }

    void TestFloor()
    {
        // Rule 20: after the first falls, the last two leave the floor inside 10 s at the bots' throughput.
        uint32_t const botDps = Tune::kEffectiveRaidDps20 * Tune::kBotThroughputPct / 100;
        CHECK(botDps == 12400u);
        float const botSecs = FloorClearSeconds(20, Tune::kOathFloorPct, botDps, false);
        float const specSecs = FloorClearSeconds(20, Tune::kOathFloorPct, Tune::kEffectiveRaidDps20, false);
        CHECK(botSecs < float(Tune::kDownWindowMs) / 1000.f);
        CHECK(Near(botSecs, 84000.f / 12400.f, 0.05f));
        CHECK(specSecs < botSecs);
        // Heroic health on the heroic band (26,040 effective at 20; bots about half): still inside the window.
        CHECK(FloorClearSeconds(20, Tune::kOathFloorPct, 13020, true) < 10.f);
        // The level band is wider than the floor (a member held at the floor never blocks the others' leveling).
        CHECK(Tune::kOathLevelPct > Tune::kOathFloorPct);
        // BR-TK: evened inside the floor (the bars reach it within 2%), the backstop outside the level band.
        CHECK(Tune::kOathEvenPct > 0.f && Tune::kOathEvenPct <= Tune::kOathFloorPct);
        CHECK(Tune::kOathLevelHoldPct > Tune::kOathLevelPct);
        // BR-F (R-BR m2): Lor'Khan's shield first outranks the kill-together group (both by guid: the higher
        // priority wins; BM zg_bmz1_test TestThekalShieldFirst pins the pick on this descriptor shape).
        CHECK(Tune::kShieldFirstPriority > Tune::kOathPriority);
        CHECK(Tune::kOathPriority > 0);
    }

    // BR-TK: the "zg thekal balance" readout.
    void TestBalance()
    {
        std::array<bool, MEMBER_COUNT> const all{ { true, true, true } };
        // The run at 13:47:29: Lor'Khan held at the floor with Thekal at 71.
        OathBalance b = BalanceOf({ { 71.f, 3.f, 60.f } }, all);
        CHECK(b.top == MEMBER_THEKAL && Near(b.spread, 68.f, 0.01f));
        b = BalanceOf({ { 40.f, 41.5f, 39.f } }, all);
        CHECK(b.top == MEMBER_LORKHAN && Near(b.spread, 2.5f, 0.01f));
        // A member lying dead is left out of both.
        b = BalanceOf({ { 50.f, 0.f, 45.f } }, { { true, false, true } });
        CHECK(b.top == MEMBER_THEKAL && Near(b.spread, 5.f, 0.01f));
        b = BalanceOf({ { 50.f, 60.f, 45.f } }, { { false, false, false } });
        CHECK(b.top == MEMBER_COUNT && b.spread == 0.f);
    }

    void TestHall()
    {
        // Section 7 #16 A: the tank spot at the east end, inside the hall, clear of the cut-out (y -2010..-1995,
        // x -11714..-11687) and the east wall (y -2023 at x -11700).
        CHECK(kThekalTankSpot.y < -2010.f && kThekalTankSpot.y > -2023.f);
        CHECK(kThekalTankSpot.x > kArenaHallMin.x && kThekalTankSpot.x < kArenaHallMax.x);
        // Zath's spot is apart from Thekal's: farther than the heroic storm's 26 yd from the tank spot (the storm
        // walks, so it can still reach him; the normal 10 yd circle starts well clear).
        CHECK(Dist2d(kThekalTankSpot, kZathTankSpot) > 30.f);
        // Both spots and the altar's corridor mouth inside the pick radius.
        CHECK(Dist2d(kThekalTankSpot, kHallCenter) < kPickRadiusYd);
        CHECK(Dist2d(kZathTankSpot, kHallCenter) < kPickRadiusYd);
        Spot const altar{ -11697.25f, -1944.48f, 56.42f };
        CHECK(Dist2d(altar, kHallCenter) < kPickRadiusYd);
        // The arena's boxes hold the spawn and the corridor.
        Spot const spawn{ kThekalSpawn.x, kThekalSpawn.y, kThekalSpawn.z };
        CHECK(spawn.x > kArenaHallMin.x && spawn.x < kArenaHallMax.x && spawn.y > kArenaHallMin.y
            && spawn.y < kArenaHallMax.y && spawn.z > kArenaHallMin.z && spawn.z < kArenaHallMax.z);
        CHECK(altar.x > kArenaCorridorMin.x && altar.x < kArenaCorridorMax.x && altar.y > kArenaCorridorMin.y
            && altar.y < kArenaCorridorMax.y);
    }

    void TestBeats()
    {
        // Rule 30: when do these beats meet (phase 1 from the pull, phase 2 from the tiger).
        uint32_t const until = Tune::kHardEnrageMs;
        // The Blessing (15, 30, 45 ...) and Thekal's Cleave (6, 21, 36 ...): never on the same second.
        CHECK(BeatsMeet(Tune::kBlessingFirstMs, Tune::kBlessingEveryMs, Tune::kCleaveFirstMs, Tune::kCleaveEveryMs,
            until) == 0u);
        // The Blessing and Silence (9, 29, 49 ...): never.
        CHECK(BeatsMeet(Tune::kBlessingFirstMs, Tune::kBlessingEveryMs, Tune::kSilenceFirstMs,
            Tune::kSilenceEveryMs, until) == 0u);
        // The Blessing and Great Heal (12, 32, 52 ...): never; Lor'Khan's Prayer and his Great Heal never start at
        // once (the Prayer holds his casts anyway).
        CHECK(BeatsMeet(Tune::kBlessingFirstMs, Tune::kBlessingEveryMs, Tune::kGreatHealFirstMs,
            Tune::kGreatHealEveryMs, until) == 0u);
        // Phase 2 (ms from the tiger): Pounce (8, 23, 38 ...) and Force Punch (5, 23, 41 ...) meet at 23 s; the Punch
        // goes first and the Pounce waits a beat (BeatTiger: else-if on a busy cast).
        CHECK(BeatsMeet(Tune::kPounceFirstMs, Tune::kPounceEveryMs, Tune::kPunchFirstMs, Tune::kPunchEveryMs,
            until) == 23000u);
        // Roar (12, 32 ...) and the Guardians (10, 40, 70 ...): never; Roar and Maul (10, 30, 50 ...): never.
        CHECK(BeatsMeet(Tune::kRoarFirstMs, Tune::kRoarEveryMs, Tune::kGuardiansFirstMs, Tune::kGuardiansEveryMs,
            until) == 0u);
        CHECK(BeatsMeet(Tune::kRoarFirstMs, Tune::kRoarEveryMs, Tune::kMaulFirstMs, Tune::kMaulEveryMs, until)
            == 0u);
        // The Guardians (10, 40 ...) and Maul (10, 30, 50 ...) meet at 10 s and every minute: both instant.
        CHECK(BeatsMeet(Tune::kGuardiansFirstMs, Tune::kGuardiansEveryMs, Tune::kMaulFirstMs, Tune::kMaulEveryMs,
            until) == 10000u);
        // NextDue: on its grid, no catch-up burst after a stall.
        CHECK(NextDue(15000, 15000, 15000) == 30000u);
        CHECK(NextDue(15000, 15000, 50000) == 57500u);
        // The hard enrage (7:30) is past the 5:00 kill; a broken oath costs about 30 s (SPEC "Tuning").
        CHECK(Tune::kHardEnrageMs == 450000u);
    }
}

int main()
{
    TestIds();
    TestHealth();
    TestOath();
    TestFury();
    TestBlessing();
    TestBladestorm();
    TestMaulAndShield();
    TestFloor();
    TestBalance();
    TestHall();
    TestBeats();
    return Report("zg_thekal_test");
}
