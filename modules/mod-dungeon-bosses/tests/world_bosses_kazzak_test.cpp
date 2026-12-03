// Host tests for KazzakLogic.h (T1 world bosses W2, Lord Kazzak 12397; HANDOFF section 5): the slice, the units, the
// tags (the world-bosses-shapes drill's Kazzak block), the Doom Clock and its bites, a soul's arrival heal and bite,
// the death's half heal, Twisted Reflection's cadence and its heal (tanks never picked, players with no wave job
// first), the marks (never the same player, Mark never a tank, Brand bearers spread), the Brand split, the four-inside
// bite and the dead bearer's fizzle, the Scar on Brand damage only, bursts 0.3 s apart and never within 1 s of a
// volley, Frenzy at 1:00 / 2:00 / 3:00, rifts and shades on ground bearings (the framework's ground rule with a fake
// height function) with rifts 16 yd apart, the shade walk of 12 s, the missed-swap cap on Void Bolt, the fight-end
// clock, the counts at 10 / 20 / 25 / 30 / 40 players.
#include "../src/WorldBosses/KazzakLogic.h"
#include "../src/WorldBosses/WorldBossKitLogic.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

using namespace KazzakRework;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // A deterministic rand(n) for the picks.
    struct Lcg
    {
        std::uint32_t s = 12345;
        std::uint32_t operator()(std::uint32_t n)
        {
            s = s * 1103515245u + 12345u;
            return n ? (s >> 16) % n : 0;
        }
    };

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 215290 && kSpellSlice.last == 215369);
        CHECK(SPELL_SUPREME_MODE == 215290);
        CHECK(SPELL_SOUL_RELEASE == 215290 + kSpellCount - 1);
        CHECK(kSpellCount <= kSpellSlice.Size());
        // the handoff's suggested ids kept where WS0's stub used them
        CHECK(SPELL_SIPHONED_SOUL_MARK == WorldBossesRework::kSuggestedSiphonedSoulMark);
        CHECK(SPELL_SIPHONED_SOUL == WorldBossesRework::kSuggestedSiphonedSoul);
        CHECK(NPC_HARVESTED_SOUL == 301315 && NPC_DEATH_SHADE == 301316 && NPC_KAZZAK_INFERNAL == 301317
            && NPC_FEL_RIFT == 301318);
        // never a stock row of Doom Lord Kazzak's set (section 7 #7 A); Cleave is cast unchanged
        for (std::uint32_t stock : { 31779u, 36706u, 32963u, 32964u, 21063u, 21064u, 21066u, 21056u, 21058u, 21053u,
            21054u, 30354u })
            CHECK(!kSpellSlice.Contains(stock));
        CHECK(SPELL_STOCK_CLEAVE == 31779);
        // the drill's Kazzak block (WorldBossesDrillTags.h: 50 Mark, 51 Brand, 52 rift, 53 Immolation)
        CHECK(TAG_MARK_OF_KAZZAK == 50 && TAG_BRAND == 51 && TAG_FEL_RIFT == 52 && TAG_IMMOLATION == 53);
        // text groups: stock 0-7 untouched, new 8-13
        CHECK(EMOTE_SOUL_HARVEST == 8 && EMOTE_MARKS == 9 && SAY_CLOCK_ZERO == 10 && SAY_SOUL_ARRIVES == 11
            && SAY_RIFTS == 12 && SAY_PLAYER_KILL == 13);
        CHECK(WorldBossesRework::kKazzak.entry == 12397 && WorldBossesRework::kKazzak.healthPerPlayer == 198000);
    }

    void TestClock()
    {
        // KZ1: 4 min from the pull; a soul 10 s, a failed mark 5 s; nothing gives time back; never below zero.
        DoomClock c;
        CHECK(c.LeftAt(0) == 240000);
        CHECK(c.LeftAt(100000) == 140000);
        CHECK(c.Bite(100000, Tune::kBiteSoulMs) == 130000);
        CHECK(c.Bite(100000, Tune::kBiteMarkMs) == 125000);
        CHECK(c.Bite(100000, Tune::kBiteBrandMs) == 120000);
        CHECK(c.bites == 3 && c.bittenMs == 20000);
        CHECK(c.deadlineMs == 220000);
        CHECK(!c.ZeroAt(219999) && c.ZeroAt(220000) && c.LeftAt(300000) == 0);
        // a bite at 3 s left takes only 3 s
        DoomClock d;
        CHECK(d.Bite(237000, Tune::kBiteSoulMs) == 0);
        CHECK(d.bittenMs == 3000 && d.ZeroAt(237000));
        // `.wbtest clock`: the one way up
        d.SetLeft(237000, 60000);
        CHECK(d.LeftAt(237000) == 60000);
        // R-1 KZ m5: the fight-end summary reads the time left at the last update, not the deadline (the fight clock
        // reads 0 once the fight is over)
        DoomClock e;
        e.Note(100000);
        CHECK(e.lastLeftMs == 140000);
        e.Bite(150000, Tune::kBiteSoulMs);
        CHECK(e.lastLeftMs == 80000);
        CHECK(e.LeftAt(0) == 230000);       // what the old summary printed at the fight's end
        e.Note(200000);
        CHECK(e.lastLeftMs == 30000);
        e.Note(260000);
        CHECK(e.lastLeftMs == 0);
        // at zero: a 30% volley every second
        CHECK(Tune::kClockVolleyEveryMs == 1000 && Near(Tune::kClockVolleyPct, 30.f));
        // the spec's margin: two arrived deaths (10 s each) and eight failed marks (5 s each) are 60 s
        DoomClock m;
        for (int i = 0; i < 2; ++i)
            m.Bite(0, Tune::kBiteSoulMs);
        for (int i = 0; i < 8; ++i)
            m.Bite(0, Tune::kBiteMarkMs);
        CHECK(m.LeftAt(0) == 180000);
    }

    void TestHeals()
    {
        // KZ2 (rulings 30, 43): 95,000 a soul, a death 47,500 at once and a full soul if its shade arrives.
        CHECK(Tune::kCaptureSoulHeal == 95000 && Tune::kDeathSoulHeal == 47500);
        CHECK(Near(Tune::kDeathSoulYd, 50.f));
        // KZ4 (ruling 30, section 7 #27 A): 33,000 for a hit above 0 after absorbs; nothing for an absorbed hit.
        CHECK(TwistedHealFor(1) == 33000 && TwistedHealFor(5000) == 33000 && TwistedHealFor(0) == 0);
        // four bearers through one volley: 132,000 (SPEC)
        CHECK(4 * TwistedHealFor(618) == 132000);
        CHECK(Tune::kTwistedMs == 45000 && Tune::kTwistedPerPlayers == 5);
    }

    void TestBeat()
    {
        // KZ3: 15% every 8 s from 8 s; Twisted Reflection after every second volley (16 s, 32 s ...)
        CHECK(BeatVolleyAt(1) == 8000 && BeatVolleyAt(2) == 16000 && BeatVolleyAt(30) == 240000);
        CHECK(!TwistedAfterVolley(1) && TwistedAfterVolley(2) && !TwistedAfterVolley(3) && TwistedAfterVolley(4));
        CHECK(Near(Tune::kVolleyPct, 15.f));
        // the bolts land before the debuff goes on: 60 yd at the missile speed within the delay
        CHECK(60.f / Tune::kVolleyMissileSpeed * 1000.f <= float(Tune::kTwistedDelayMs));
        // 8 s to dispel before the next volley, less the landing delay
        CHECK(Tune::kVolleyEveryMs - Tune::kTwistedDelayMs >= 6000);

        // KZ8: Frenzy at 1:00, 2:00, 3:00, 10 s, five volleys 2 s apart at +30%
        CHECK(Tune::kFrenzyAtMs[0] == 60000 && Tune::kFrenzyAtMs[1] == 120000 && Tune::kFrenzyAtMs[2] == 180000);
        CHECK(FrenzyAt(59999) == -1 && FrenzyAt(60000) == 0 && FrenzyAt(69999) == 0 && FrenzyAt(70000) == -1);
        CHECK(FrenzyAt(125000) == 1 && FrenzyAt(185000) == 2 && FrenzyAt(200000) == -1);
        CHECK(FrenzyVolleyAt(0, 1) == 62000 && FrenzyVolleyAt(0, 5) == 70000);
        CHECK(Near(Tune::kFrenzyVolleyPct, 19.5f));
        // a beat volley on a Frenzy volley's second is that volley (64 s, 128 s, 184 s), not a second cast
        CHECK(BeatMergesIntoFrenzy(64000) && BeatMergesIntoFrenzy(128000) && BeatMergesIntoFrenzy(184000));
        CHECK(!BeatMergesIntoFrenzy(56000) && !BeatMergesIntoFrenzy(120000) && !BeatMergesIntoFrenzy(72000));
        std::vector<std::uint32_t> const volleys = VolleyTimes(Tune::kClockMs);
        CHECK(std::is_sorted(volleys.begin(), volleys.end()));
        CHECK(std::adjacent_find(volleys.begin(), volleys.end()) == volleys.end());
        // 30 beats and 15 Frenzy volleys, 3 merged
        CHECK(volleys.size() == 30 + 15 - 3);
        std::uint32_t inFrenzy = 0;
        for (std::uint32_t v : volleys)
            if (v > 60000 && v <= 70000)
                ++inFrenzy;
        CHECK(inFrenzy == Tune::kFrenzyVolleys);
    }

    void TestSchedule()
    {
        // SPEC 512-513: Brand bursts at 0:18 and every 20 s after, never within 1 s of a volley (beat or Frenzy),
        // up to four Brands (40 players) 0.3 s apart.
        CHECK(MarkWaveAt(1) == 10000 && MarkWaveAt(2) == 30000);
        CHECK(MarkWaveAt(1) + BrandBurstDelay(0) == 18000);
        CHECK(BrandBurstDelay(1) - BrandBurstDelay(0) == 300);
        std::vector<std::uint32_t> const volleys = VolleyTimes(Tune::kClockMs + 20000);
        for (std::uint32_t n = 1; MarkWaveAt(n) + BrandBurstDelay(3) <= Tune::kClockMs; ++n)
            for (std::uint32_t i = 0; i < 4; ++i)
            {
                std::uint32_t const burst = MarkWaveAt(n) + BrandBurstDelay(i);
                CHECK(GapToVolley(burst, volleys) > 1000);
            }
        // the harvests sit between waves and Frenzies
        CHECK(Tune::kHarvestAtMs[0] == 30000 && Tune::kHarvestAtMs[1] == 90000 && Tune::kHarvestAtMs[2] == 150000);
        // the curse and the glow outlast their bursts (rule 37)
        CHECK(Tune::kMarkAuraMs > Tune::kMarkFuseMs);
        CHECK(Tune::kBrandAuraMs > BrandBurstDelay(3));
        // the Scar covers the next Brands of a wave (0.3 s apart) and has gone by the next wave
        CHECK(Tune::kScarMs > Tune::kBrandStaggerMs && Tune::kScarMs < Tune::kMarksEveryMs);
        // Void Bolt every 16 s; Voidbound 20 s (STAGE-G1 Q2: the spec value until ruled)
        CHECK(Tune::kVoidBoltEveryMs == 16000 && Tune::kVoidboundMs == 20000 && Tune::kVoidBoltCastMs == 1500);
        CHECK(Near(Tune::kVoidBoltTankPct, 60.f) && Tune::kVoidboundTakenPct == 50);
        // design batch 9 A: a missed swap (60% x 1.5 = 90%) is capped at 75% of the tank's max health
        CHECK(Tune::kMissedSwapCapPct == 75);
        CHECK(Tune::kVoidBoltTankPct * (100.f + float(Tune::kVoidboundTakenPct)) / 100.f > 75.f);
        CHECK(VoidBoltHit(9000, 10000, true) == 7500);      // 90% of a 10,000 tank capped to 75%
        CHECK(VoidBoltHit(9000, 10000, false) == 9000);     // a fresh tank: never touched
        CHECK(VoidBoltHit(6000, 10000, true) == 6000);      // under the cap
        CHECK(VoidBoltHit(4000000000u, 4000000000u, true) == 3000000000u);  // no overflow
        CHECK(VoidBoltHit(100, 0, true) == 0);
        CHECK(Tune::kThunderclapMinMs == 10000 && Tune::kThunderclapMaxMs == 14000 && Near(Tune::kThunderclapYd, 20.f));
    }

    std::vector<Candidate> Raid(std::uint32_t n)
    {
        std::vector<Candidate> out;
        for (std::uint32_t i = 0; i < n; ++i)
        {
            Candidate c;
            c.key = 1000 + i;
            c.currentTank = i == 0;
            c.tankSpec = i == 0 || i == 1;
            // melee bunched near the boss, ranged on an arc at 25-30 yd
            float const a = float(i) * 0.7f;
            float const r = i < 8 ? 3.f : 25.f + float(i % 3) * 2.5f;
            c.x = r * std::cos(a);
            c.y = r * std::sin(a);
            out.push_back(c);
        }
        return out;
    }

    void TestPicks()
    {
        Lcg rand;
        for (std::uint32_t players : { 10u, 20u, 25u, 30u, 40u })
            for (int round = 0; round < 50; ++round)
            {
                std::vector<Candidate> raid = Raid(players);
                std::uint32_t const per5 = DungeonKit::RaidCount::Targets(players, Tune::kMarkPerPlayers);
                std::uint32_t const per10 = DungeonKit::RaidCount::Targets(players, Tune::kBrandPerPlayers);
                // KZ4: never a tank, distinct, players without it first
                for (std::size_t i = 2; i < raid.size(); i += 3)
                    raid[i].twisted = true;
                std::vector<Key> const tw = PickTwisted(raid, per5, rand);
                CHECK(tw.size() == per5);
                CHECK(std::set<Key>(tw.begin(), tw.end()).size() == tw.size());
                for (Key k : tw)
                {
                    CHECK(k != 1000 && k != 1001);
                    CHECK(!raid[k - 1000].twisted);
                }
                // KZ5 / KZ6: the two sets never share a player; the Mark never the current tank
                MarkWave const wave = PickMarkWave(raid, per10, per5, rand);
                CHECK(wave.brands.size() == per10 && wave.marks.size() == per5);
                std::set<Key> all(wave.brands.begin(), wave.brands.end());
                all.insert(wave.marks.begin(), wave.marks.end());
                CHECK(all.size() == wave.brands.size() + wave.marks.size());
                // design batch 8 A: never a tank (the victim 1000 or the off tank 1001)
                for (Key k : wave.marks)
                    CHECK(k != 1000 && k != 1001);
                // the Brands spread when the raid allows: pairs at least kBrandApartYd apart
                for (std::size_t i = 0; i < wave.brands.size(); ++i)
                    for (std::size_t j = i + 1; j < wave.brands.size(); ++j)
                    {
                        Candidate const& a = raid[wave.brands[i] - 1000];
                        Candidate const& b = raid[wave.brands[j] - 1000];
                        CHECK(std::hypot(a.x - b.x, a.y - b.y) >= Tune::kBrandApartYd);
                    }
            }
        // three players: a tank may carry a Brand (tanks included), never a Mark; the one non-tank carries the Mark
        // unless the Brand took him; with only the two tanks no Mark at all
        std::vector<Candidate> three = Raid(3);
        for (int round = 0; round < 20; ++round)
        {
            MarkWave const w = PickMarkWave(three, 1, 1, rand);
            CHECK(w.brands.size() == 1 && w.marks.size() <= 1);
            CHECK(w.marks.size() == 1 || w.brands[0] == 1002);
            for (Key k : w.marks)
                CHECK(k == 1002 && k != w.brands[0]);
        }
        std::vector<Candidate> two = Raid(2);
        for (int round = 0; round < 20; ++round)
        {
            MarkWave const w = PickMarkWave(two, 1, 1, rand);
            CHECK(w.brands.size() == 1 && w.marks.empty());
        }
        // the off tank alone (his victim elsewhere): still never a Mark
        std::vector<Candidate> offTank = Raid(4);
        offTank[0].currentTank = false;
        offTank[0].tankSpec = false;
        for (int round = 0; round < 20; ++round)
            for (Key k : PickMarkWave(offTank, 1, 2, rand).marks)
                CHECK(k != 1001);
        // everyone bunched: the Brands still come (the spread is a preference)
        std::vector<Candidate> bunch = Raid(20);
        for (Candidate& c : bunch)
            c.x = c.y = 0.f;
        CHECK(PickBrandBearers(bunch, 2, rand).size() == 2);
        // nobody but tanks: no Twisted Reflection at all
        std::vector<Candidate> tanks = Raid(2);
        CHECK(PickTwisted(tanks, 2, rand).empty());
        // counts (ruling 3: round half up, minimum 1, clamped 10-40)
        CHECK(DungeonKit::RaidCount::Targets(20, 5) == 4 && DungeonKit::RaidCount::Targets(20, 10) == 2);
        CHECK(DungeonKit::RaidCount::Targets(25, 10) == 3 && DungeonKit::RaidCount::Targets(40, 5) == 8);
        CHECK(DungeonKit::RaidCount::Targets(5, 10) == 1 && DungeonKit::RaidCount::Targets(10, 5) == 2);
    }

    // Design batch 7 A (R-1 KZ M1): Twisted Reflection lands mid-wave on 6 of its 14 casts; it takes players with no
    // wave job (no Mark, no Brand, not in a live Brand's share) first, then a refresh of a bearer, and a busy player
    // only when nobody else is left.
    void TestTwistedPrefersNoWaveJob()
    {
        Lcg rand;
        for (std::uint32_t players : { 10u, 20u, 40u })
        {
            std::uint32_t const per5 = DungeonKit::RaidCount::Targets(players, Tune::kTwistedPerPlayers);
            std::uint32_t const marks = DungeonKit::RaidCount::Targets(players, Tune::kMarkPerPlayers);
            std::uint32_t const brands = DungeonKit::RaidCount::Targets(players, Tune::kBrandPerPlayers);
            for (int round = 0; round < 50; ++round)
            {
                // a live wave: the wave's bearers and carriers, and three sharers on each bearer
                std::vector<Candidate> raid = Raid(players);
                MarkWave const wave = PickMarkWave(raid, brands, marks, rand);
                std::uint32_t busy = 0;
                for (Key k : wave.marks)
                    raid[k - 1000].busy = true;
                for (Key k : wave.brands)
                    raid[k - 1000].busy = true;
                for (Candidate& c : raid)
                    if (!c.busy && !IsTank(c) && busy < 3 * brands)
                    {
                        c.busy = true;
                        ++busy;
                    }
                std::uint32_t freeCount = 0;
                for (Candidate const& c : raid)
                    freeCount += !IsTank(c) && !c.busy ? 1 : 0;
                std::vector<Key> const tw = PickTwisted(raid, per5, rand);
                CHECK(tw.size() == per5);
                std::uint32_t busyPicked = 0;
                for (Key k : tw)
                {
                    CHECK(!IsTank(raid[k - 1000]));
                    busyPicked += raid[k - 1000].busy ? 1 : 0;
                }
                // a busy player only once every free one is taken
                CHECK(busyPicked == (per5 > freeCount ? per5 - freeCount : 0));
            }
        }
        // the tiers: free, then a free refresh, then busy, then busy and bearing it
        Candidate c;
        CHECK(TwistedTier(c) == 0);
        c.twisted = true;
        CHECK(TwistedTier(c) == 1);
        c.busy = true;
        CHECK(TwistedTier(c) == 3);
        c.twisted = false;
        CHECK(TwistedTier(c) == 2);
        // a refresh of a free bearer comes before any busy player
        std::vector<Candidate> raid = Raid(6);
        raid[2].twisted = true;
        raid[3].busy = true;
        raid[4].busy = true;
        raid[5].busy = true;
        for (int round = 0; round < 20; ++round)
        {
            std::vector<Key> const tw = PickTwisted(raid, 2, rand);
            CHECK(tw.size() == 2 && std::find(tw.begin(), tw.end(), Key(1002)) != tw.end());
            CHECK(std::count_if(tw.begin(), tw.end(), [&raid](Key k) { return raid[k - 1000].busy; }) == 1);
        }
        // everyone busy: still the asked count (the fallback the boss logs), never a tank
        for (Candidate& r : raid)
            r.busy = true;
        std::vector<Key> const all = PickTwisted(raid, 4, rand);
        CHECK(all.size() == 4);
        for (Key k : all)
            CHECK(k != 1000 && k != 1001);
    }

    void TestBrand()
    {
        // ruling 35: 200% of the non-tank row (4,120) split among everyone inside, the bearer included
        std::uint32_t const total = 8240;
        CHECK(Near(Tune::kBrandTotalPct, 200.f));
        std::vector<std::uint32_t> two = DungeonKit::SplitDamage(total, 2, 0);
        CHECK(two[0] == 4120 && two[1] == 4120);
        std::vector<std::uint32_t> four = DungeonKit::SplitDamage(total, 4, 0);
        CHECK(four[0] == 2060 && four[3] == 2060);
        std::vector<std::uint32_t> eight = DungeonKit::SplitDamage(total, 8, 0);
        CHECK(eight[0] == 1030);
        // fewer than four inside bites the clock; four does not
        CHECK(BrandShort(1) && BrandShort(3) && !BrandShort(4) && !BrandShort(8));
        CHECK(Tune::kBrandSoakCount + 1 == Tune::kBrandNeed);
        // ruling 40: the Scar makes a second Brand eleven-fold, and only a Brand's share reads it
        CHECK(BrandHit(2060, false) == 2060 && BrandHit(2060, true) == 22660);
        CHECK(BrandHit(2060, true) > 4120);     // a group standing in two Brands dies
        CHECK(Tune::kScarMultiplier == 11);
        // the bearers' spread fits two shares and a gap
        CHECK(Tune::kBrandApartYd > 2.f * Tune::kBrandYd);
        // R-1 KZ m2: a bearer dead, released (a ghost is still in the map, not alive) or gone: the Brand fizzles
        CHECK(!BrandFizzles(true, true));
        CHECK(BrandFizzles(true, false));
        CHECK(BrandFizzles(false, false));
    }

    // The ground rule on a fake map: a basin floor at z 2, a pit (z -20) north-east beyond 20 yd (the east rim of
    // wp6-9), a ledge 9 yd up to the west beyond 22 yd.
    std::optional<float> FakeFloor(float x, float y, float /*refZ*/)
    {
        if (x > 20.f && y < -5.f)
            return -20.f;
        if (y > 22.f)
            return 11.f;
        return 2.f;
    }

    void TestGround()
    {
        auto reach = [](float, float, float) { return true; };
        WorldBossKit::GroundRule const rule;
        // rifts 25 yd out: an asked bearing into the pit steps 45 degrees until it is on his ground
        for (float b : RiftBearings(4, 0.f))
        {
            std::optional<WorldBossKit::GroundSpot> s = WorldBossKit::PickRingSpot(0.f, 0.f, 2.f, Tune::kRiftYd, b,
                FakeFloor, reach, rule);
            CHECK(s.has_value());
            if (!s)
                continue;
            CHECK(Near(s->z, 2.f));
            CHECK(Near(std::hypot(s->x, s->y), Tune::kRiftYd, 0.05f));
            CHECK(!(s->x > 20.f && s->y < -5.f));
            CHECK(s->y <= 22.f);
        }
        // a shade 30 yd out toward the pit's middle (bearing -45 degrees) lands on the basin
        std::optional<WorldBossKit::GroundSpot> shade = WorldBossKit::PickRingSpot(0.f, 0.f, 2.f, Tune::kShadeRingYd,
            -0.785f, FakeFloor, reach, rule);
        CHECK(shade.has_value() && shade->tries > 1 && Near(shade->z, 2.f));
        // the rifts ask evenly spread bearings
        std::vector<float> const four = RiftBearings(4, 1.f);
        CHECK(four.size() == 4 && Near(four[1] - four[0], 1.5708f, 0.001f));
        CHECK(RiftBearings(0, 0.f).empty());
        for (float b : RiftBearings(3, 6.f))
            CHECK(b >= 0.f && b < 6.2832f);
        // R-1 KZ m3: on ground where one arc passes (0 to 90 degrees) the plain ring rule puts two rifts on one
        // spot; PlaceRifts keeps every pair of landings 16 yd apart (two 8 yd circles never overlap) and skips the rest
        auto arcFloor = [](float x, float y, float /*refZ*/) -> std::optional<float>
        {
            float const a = std::atan2(y, x);
            return a >= -0.01f && a <= 1.58f ? std::optional<float>(2.f) : std::nullopt;
        };
        std::vector<float> const asked = RiftBearings(3, 0.5f);
        std::vector<std::pair<float, float>> plain;
        for (float b : asked)
            if (std::optional<WorldBossKit::GroundSpot> s = WorldBossKit::PickRingSpot(0.f, 0.f, 2.f, Tune::kRiftYd, b,
                arcFloor, reach, rule))
                plain.emplace_back(s->x, s->y);
        bool overlap = false;
        for (std::size_t i = 0; i < plain.size(); ++i)
            for (std::size_t j = i + 1; j < plain.size(); ++j)
                overlap = overlap || std::hypot(plain[i].first - plain[j].first,
                    plain[i].second - plain[j].second) < Tune::kRiftApartYd;
        CHECK(overlap);     // the bug the review found
        WorldBossKit::GroundRule one;
        one.bearings = 1;
        auto pick = [&](float ringYd, float bearing) -> std::optional<RiftSpot>
        {
            std::optional<WorldBossKit::GroundSpot> const g = WorldBossKit::PickRingSpot(0.f, 0.f, 2.f, ringYd,
                bearing, arcFloor, reach, one);
            if (!g)
                return std::nullopt;
            RiftSpot s;
            s.x = g->x;
            s.y = g->y;
            s.z = g->z;
            return s;
        };
        std::vector<std::optional<RiftSpot>> const placed = PlaceRifts(asked, pick);
        CHECK(placed.size() == asked.size());
        std::vector<RiftSpot> got;
        for (std::optional<RiftSpot> const& s : placed)
            if (s)
                got.push_back(*s);
        CHECK(got.size() >= 2);
        for (std::size_t i = 0; i < got.size(); ++i)
        {
            CHECK(Near(std::hypot(got[i].x, got[i].y), got[i].ringYd, 0.05f));
            for (std::size_t j = i + 1; j < got.size(); ++j)
                CHECK(std::hypot(got[i].x - got[j].x, got[i].y - got[j].y) >= Tune::kRiftApartYd);
        }
        // open ground: every rift on the 25 yd ring at its asked bearing, first try
        auto open = [](float, float, float) -> std::optional<float> { return 2.f; };
        auto pickOpen = [&](float ringYd, float bearing) -> std::optional<RiftSpot>
        {
            std::optional<WorldBossKit::GroundSpot> const g = WorldBossKit::PickRingSpot(0.f, 0.f, 2.f, ringYd,
                bearing, open, reach, one);
            if (!g)
                return std::nullopt;
            RiftSpot s;
            s.x = g->x;
            s.y = g->y;
            s.z = g->z;
            return s;
        };
        for (std::uint32_t n : { 1u, 2u, 3u, 4u })
            for (std::optional<RiftSpot> const& s : PlaceRifts(RiftBearings(n, 1.f), pickOpen))
                CHECK(s && s->tries == 1 && Near(s->ringYd, Tune::kRiftYd));
        // no ground at all: every rift skipped
        auto none = [](float, float, float) -> std::optional<float> { return std::nullopt; };
        auto pickNone = [&](float ringYd, float bearing) -> std::optional<RiftSpot>
        {
            if (!WorldBossKit::PickRingSpot(0.f, 0.f, 2.f, ringYd, bearing, none, reach, one))
                return std::nullopt;
            return RiftSpot{};
        };
        for (std::optional<RiftSpot> const& s : PlaceRifts(RiftBearings(2, 0.f), pickNone))
            CHECK(!s);
        // the landing: 8 yd, 50%, 5 s after the rift, the meteor 2.5 s before
        CHECK(Tune::kRiftLandMs == 5000 && Tune::kInfernoLeadMs == 2500 && Near(Tune::kLandYd, 8.f)
            && Near(Tune::kLandPct, 50.f));
        CHECK(Near(Tune::kRiftDiscScale, 8.f / 4.8f));
    }

    void TestShades()
    {
        // ruling 42: 30 yd in about 12 s (2.5 yd/s, the creature walk speed 1.0), 50,000 flat
        CHECK(Near(Tune::kShadeSpeedYdPerSec, 2.5f));
        CHECK(ShadeWalkMs(Tune::kShadeRingYd) >= 11000 && ShadeWalkMs(Tune::kShadeRingYd) <= 12000);
        CHECK(ShadeWalkMs(1.f) == 0);
        CHECK(Tune::kShadeHealth == 50000 && Tune::kDeathShadeHealth == 50000);
        CHECK(Near(Tune::kShadeScale, 2.f) && Near(Tune::kDeathShadeScale, 1.5f));
        // three DPS at 2,000 kill one in about 8 s, inside the walk (SPEC)
        CHECK(float(Tune::kShadeHealth) / 6000.f < float(ShadeWalkMs(Tune::kShadeRingYd)) / 1000.f);
        // KZ10 (ruling 41): 100,000, Immolation 10% every 2 s within 8 yd
        CHECK(Tune::kInfernalHealth == 100000 && Near(Tune::kImmolationPct, 10.f) && Tune::kImmolationTickMs == 2000
            && Near(Tune::kImmolationYd, 8.f));
    }
}

int main()
{
    TestSlice();
    TestClock();
    TestHeals();
    TestBeat();
    TestSchedule();
    TestPicks();
    TestTwistedPrefersNoWaveJob();
    TestBrand();
    TestGround();
    TestShades();
    return Report("world_bosses_kazzak_test");
}
