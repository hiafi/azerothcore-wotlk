// Host tests for BruegalLogic.h (Stormwind Stockade D2, Bruegal Ironknuckle (1720)): the spell slice, the beats and
// the heroic chain's timeline (SP "Chain Gang": two at 5 s, all five at 41 s, 7 yd at 53 s, 4 yd at 89 s), the link
// chain (append, remove and rejoin, arming), the stretch test and the re-snap lockout, the snap's middle and its floor
// clamp (rule 44), the Haymaker pool (a cuffed player while any are cuffed; the heroic pair on two different ones),
// the Shank, the tags against G1's drill numbers, and the moved spawn (section 7 #18 A).
#include "../src/Stockade/BruegalLogic.h"
#include "check.h"
#include <cmath>
#include <set>

using namespace StockadeBruegal;
using DungeonKit::Vec2;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool Near(Vec2 a, Vec2 b, float eps = 0.01f)
    {
        return Near(a.x, b.x, eps) && Near(a.y, b.y, eps);
    }

    void TestSpells()
    {
        CHECK(kSpellSlice.first == 216640 && kSpellSlice.last == 216689);
        std::set<std::uint32_t> ids{ SPELL_SLAP_ON_THE_CUFFS, SPELL_CUFFED, SPELL_CUFF_CHAIN, SPELL_SNAPPED_TAUT,
            SPELL_SNAP_DRAG, SPELL_HAYMAKER_CAST, SPELL_HAYMAKER, SPELL_HAYMAKER_LUNGE, SPELL_RATTLE_THE_CHAIN,
            SPELL_PRISON_SHANK_DRAW, SPELL_PRISON_SHANK };
        CHECK(ids.size() == kSpellCount);
        for (std::uint32_t id : ids)
            CHECK(kSpellSlice.Contains(id));
        CHECK(kTextCount == 7 && SAY_KILL == 6 && SAY_AGGRO == 0);
    }

    void TestTags()
    {
        // G1's kStkTag numbers (BM src/MechanicDrill.h, owner WP-G1): one sweep key for drill and fight.
        CHECK(TAG_CUFFED == 454 && TAG_HAYMAKER == 455 && TAG_CHAIN == 456 && TAG_CHAIN_SHORT == 457);
        CHECK(TAG_HAYMAKER_PAIR == 458 && TAG_HAYMAKER_SHORT == 459);
        CHECK(LinkTag(false, 8.f) == TAG_CUFFED && LinkTag(true, 8.f) == TAG_CHAIN && LinkTag(true, 5.f) == TAG_CHAIN);
        CHECK(LinkTag(true, 4.f) == TAG_CHAIN_SHORT && LinkTag(true, 1.f) == TAG_CHAIN_SHORT);
        CHECK(HaymakerTag(false, 4.f) == TAG_HAYMAKER && HaymakerTag(true, 6.f) == TAG_HAYMAKER_PAIR);
        CHECK(HaymakerTag(true, 4.f) == TAG_HAYMAKER_SHORT);
    }

    void TestBeats()
    {
        // normal: cuffings at 5, 25, 45 s; Haymakers every 10 s from 10 s (a cuffed one at 10, 30, 50)
        CHECK(CuffingAtMs(0, false) == 5000 && CuffingAtMs(1, false) == 25000 && CuffingAtMs(2, false) == 45000);
        // the pair is cuffed from the landing (1.5 s after the bar starts) for 12 s
        for (std::uint32_t n = 0; n < 3; ++n)
        {
            std::uint32_t const on = CuffingAtMs(n, false) + Tune::kCuffCastMs;
            std::uint32_t const off = on + Tune::kCuffMs;
            std::uint32_t const cuffedHaymaker = Tune::kHaymakerFirstMs + 2 * n * Tune::kHaymakerEveryMs;
            std::uint32_t const freeHaymaker = cuffedHaymaker + Tune::kHaymakerEveryMs;
            CHECK(cuffedHaymaker >= on && cuffedHaymaker < off);
            CHECK(freeHaymaker >= off);
        }
        // heroic: every 12 s from 5 s
        CHECK(CuffingAtMs(1, true) == 17000 && CuffingAtMs(3, true) == 41000 && CuffingAtMs(4, true) == 53000);
        CHECK(CuffingAtMs(7, true) == 89000);
        // rule 11: a late beat keeps its cadence, but never fires again within half a period
        CHECK(NextDue(10000, 10000, 10000) == 20000);
        CHECK(NextDue(10000, 12500, 10000) == 20000);
        CHECK(NextDue(10000, 17000, 10000) == 22000);
        CHECK(LinkWarnMs() == 4500 && NormalLinkPersistMs() == 9000);
    }

    void TestHeroicTimeline()
    {
        // SP: two at 5 s, three at 17, four at 29, all five at 41; 7 yd at 53, 6 at 65, 5 at 77, 4 at 89
        std::uint32_t const sizes[] = { 2, 3, 4, 5, 5, 5, 5, 5 };
        float const yards[] = { 8.f, 8.f, 8.f, 8.f, 7.f, 6.f, 5.f, 4.f };
        for (std::uint32_t n = 0; n < 8; ++n)
        {
            CHECK(HeroicChainSizeAfter(n + 1, 5) == sizes[n]);
            CHECK(Near(LinkYdAfter(HeroicShrinksAfter(n + 1, 5)), yards[n]));
        }
        CHECK(HeroicChainSizeAfter(0, 5) == 0 && HeroicChainSizeAfter(3, 1) == 0);
        // four alive: full at the third cuffing, shrinking from the fourth (the "nobody left to add" rule)
        CHECK(HeroicChainSizeAfter(3, 4) == 4 && HeroicShrinksAfter(3, 4) == 0 && HeroicShrinksAfter(4, 4) == 1);
        // no floor by design; the technical floor at 1 yd is logged (rule 48)
        CHECK(Near(LinkYdAfter(7), 1.f) && Near(LinkYdAfter(20), 1.f));
        CHECK(!LinkAtFloor(6) && LinkAtFloor(7) && LinkAtFloor(8));
    }

    void TestChain()
    {
        Chain chain;
        CHECK(chain.Empty() && chain.Links() == 0);
        CHECK(chain.Append(11, 0) && chain.Append(22, 4500));
        CHECK(!chain.Append(22, 0) && !chain.Append(0, 0));
        CHECK(chain.Size() == 2 && chain.Links() == 1 && chain.Last() == 22);
        CHECK(!chain.Armed(0, 4499) && chain.Armed(0, 4500) && !chain.Armed(1, 99999));
        CHECK(chain.Append(33, 16500) && chain.Append(44, 28500) && chain.Append(55, 40500));
        CHECK(!chain.Append(66, 0));    // five is the ceiling
        CHECK(chain.Links() == 4 && chain.ArmAtMs(3) == 40500);

        // a middle member dies: its neighbors join with a fresh 3 s
        std::optional<std::size_t> joined;
        CHECK(chain.Remove(33, 50000, &joined));
        CHECK(joined && *joined == 1 && chain.Size() == 4 && chain.Member(1) == 22 && chain.Member(2) == 44);
        CHECK(chain.ArmAtMs(0) == 4500 && chain.ArmAtMs(1) == 50000 && chain.ArmAtMs(2) == 40500);
        // an end member: its link just goes
        CHECK(chain.Remove(55, 60000, &joined) && !joined && chain.Links() == 2);
        CHECK(chain.Remove(11, 60000, &joined) && !joined && chain.Links() == 1 && chain.Member(0) == 22);
        CHECK(chain.ArmAtMs(0) == 50000);
        CHECK(!chain.Remove(77, 0));
        chain.ArmAll(70000);
        CHECK(chain.ArmAtMs(0) == 70000);
        CHECK(chain.Remove(22, 0) && chain.Remove(44, 0) && chain.Empty() && chain.Links() == 0);
        chain.Clear();
        CHECK(chain.Empty());
    }

    void TestSnap()
    {
        Chain pair;
        pair.Append(1, 0);
        pair.Append(2, 4500);
        std::vector<Vec2> apart{ { 140.f, 40.f }, { 150.f, 40.f } };      // 10 yd
        std::vector<Vec2> close{ { 140.f, 40.f }, { 147.f, 40.f } };      // 7 yd
        CHECK(!SnappingLink(pair, apart, 8.f, 4499, 0));                  // inside the 3 s to close
        CHECK(SnappingLink(pair, apart, 8.f, 4500, 0) == std::optional<std::size_t>(0));
        CHECK(!SnappingLink(pair, close, 8.f, 9000, 0));
        CHECK(!SnappingLink(pair, apart, 8.f, 7499, 4500));               // the 3 s re-snap lockout
        CHECK(SnappingLink(pair, apart, 8.f, 7500, 4500).has_value());
        CHECK(!SnappingLink(pair, { { 140.f, 40.f } }, 8.f, 9000, 0));     // positions must match the members

        // heroic: any link past its length snaps the gang; the shrunk length counts
        Chain gang;
        gang.Append(1, 0);
        gang.Append(2, 0);
        gang.Append(3, 0);
        std::vector<Vec2> line{ { 140.f, 40.f }, { 146.f, 40.f }, { 152.5f, 40.f } };   // links 6 and 6.5 yd
        CHECK(!SnappingLink(gang, line, 7.f, 100, 0));
        CHECK(SnappingLink(gang, line, 6.f, 100, 0) == std::optional<std::size_t>(1));

        // the middle: the pair's midpoint; the gang's mean
        CHECK(Near(GangMiddle(apart), Vec2{ 145.f, 40.f }));
        CHECK(Near(GangMiddle(line), Vec2{ 146.1667f, 40.f }));
        CHECK(Near(GangMiddle({}), Vec2{ 0.f, 0.f }));
    }

    void TestFloor()
    {
        // the open floor, the opening and the pocket are floor; the partition (x 155, y 42.25-51.2), the walls and
        // the door neck are not
        CHECK(OnCellFloor({ 146.f, 43.5f }) && OnCellFloor({ 155.f, 39.f }) && OnCellFloor({ 159.2f, 39.8f }));
        CHECK(!OnCellFloor({ 155.f, 46.f }) && !OnCellFloor({ 136.4f, 44.4f }) && !OnCellFloor({ 160.f, 50.f }));
        CHECK(!OnCellFloor({ 146.f, 52.f }) && !OnCellFloor({ 165.f, 40.f }));
        // a midpoint in the partition clamps to its nearer face
        Vec2 const p = ClampToCellFloor({ 155.3f, 46.f });
        CHECK(OnCellFloor(p) && Near(p, Vec2{ 155.8f, 46.f }));
        Vec2 const q = ClampToCellFloor({ 154.9f, 48.f });
        CHECK(OnCellFloor(q) && Near(q, Vec2{ 154.5f, 48.f }));
        // a point on the floor is kept; one past the door is pulled in
        CHECK(Near(ClampToCellFloor({ 146.f, 43.5f }), Vec2{ 146.f, 43.5f }));
        CHECK(Near(ClampToCellFloor({ 135.f, 44.4f }), Vec2{ 137.7f, 44.4f }));
        // every box is inside the room's arena
        StockadeRework::Arena const arena = StockadeRework::BruegalArena();
        for (FloorBox const& box : kCellFloor)
            for (Vec2 corner : { Vec2{ box.minX, box.minY }, Vec2{ box.maxX, box.maxY }, Vec2{ box.minX, box.maxY },
                Vec2{ box.maxX, box.minY } })
                CHECK(arena.Contains(corner, kCellFloorZ));
        // the candidates: the clamp first, then the fallbacks nearest first, all on the floor
        std::vector<Vec2> const c = SnapCandidates({ 155.3f, 46.f });
        CHECK(c.size() == 1 + kSnapFallbacks.size());
        CHECK(Near(c.front(), p));
        for (Vec2 const& v : c)
            CHECK(OnCellFloor(v));
        for (std::size_t i = 2; i < c.size(); ++i)
            CHECK(DungeonKit::Distance(c[i - 1], c.front()) <= DungeonKit::Distance(c[i], c.front()));
        // the fallbacks stay clear of the props list (rule 50) and inside the arena
        for (Vec2 const& v : kSnapFallbacks)
            CHECK(!StockadeRework::InsideProp(v) && arena.Contains(v, kCellFloorZ));
    }

    void TestHaymakerPool()
    {
        Chain pair;
        pair.Append(2, 0);
        pair.Append(4, 0);
        std::vector<std::uint64_t> const fighters{ 1, 2, 3, 4, 5 };
        // while any are cuffed: only them (the tank too, if cuffed)
        CHECK((HaymakerPool(fighters, pair) == std::vector<std::uint64_t>{ 2, 4 }));
        // the heroic second: another chained player
        CHECK((HaymakerPool(fighters, pair, 2) == std::vector<std::uint64_t>{ 4 }));
        // nobody cuffed: anyone, the tank included
        CHECK((HaymakerPool(fighters, Chain()) == fighters));
        // a lone chained player as the first: the second falls back to anyone else
        Chain one;
        one.Append(3, 0);
        CHECK((HaymakerPool(fighters, one, 3) == std::vector<std::uint64_t>{ 1, 2, 4, 5 }));
        CHECK(HaymakerPool({}, pair).empty());
    }

    void TestShank()
    {
        CHECK(!ShankDue(false, false, 50.1f) && ShankDue(false, false, 50.f) && ShankDue(false, false, 12.f));
        CHECK(ShankDue(true, false, 100.f) && !ShankDue(true, true, 100.f) && !ShankDue(false, true, 10.f));
        CHECK(Tune::kShankTickHundredths == 200 && Tune::kShankMs == 6000 && Tune::kShankTickMs == 1000);
    }

    void TestNumbers()
    {
        CHECK(Near(Tune::kSnapPct(false), 30.f) && Near(Tune::kSnapPct(true), 40.f));
        CHECK(Near(Tune::kHaymakerPct(false), 40.f) && Near(Tune::kHaymakerPct(true), 60.f));
        CHECK(Tune::kHaymakerCount(false) == 1 && Tune::kHaymakerCount(true) == 2);
        CHECK(Near(Tune::kRattlePct, 10.f) && Near(Tune::kHaymakerRadiusYd, 5.f) && Near(Tune::kLinkYd, 8.f));
        // no hit above 75% (SP approval check); the snap at 40% on the gang
        CHECK(Tune::kHaymakerPct(true) <= 75.f && Tune::kSnapPct(true) <= 75.f);
        // section 3.6: on normal a 40% hit is about 618 at level 25; heroic 60% is 2,472
        CHECK(DungeonKit::RefFlatValue(StockadeRework::kReferenceNormal25.nonTank,
            StockadeRework::kReferenceNormal25.tank, Tune::kHaymakerPct(false), false) == 618);
        CHECK(DungeonKit::RefFlatValue(StockadeRework::kReferenceHeroic.nonTank, StockadeRework::kReferenceHeroic.tank,
            Tune::kHaymakerPct(true), false) == 2472);
        // the Shank: 2% of the tank row a second (31 normal, 82 heroic)
        CHECK(DungeonKit::RefFlatValue(StockadeRework::kReferenceNormal25.nonTank,
            StockadeRework::kReferenceNormal25.tank, Tune::kShankTickHundredths / 100.f, true) == 31);
        CHECK(DungeonKit::RefFlatValue(StockadeRework::kReferenceHeroic.nonTank, StockadeRework::kReferenceHeroic.tank,
            Tune::kShankTickHundredths / 100.f, true) == 82);
    }

    void TestSpawn()
    {
        StockadeRework::Arena const arena = StockadeRework::BruegalArena();
        Vec2 const at = kSpawn.XY();
        CHECK(kSpawnGuid == 79090);
        CHECK(arena.Contains(kSpawn.XY(), kSpawn.z));
        CHECK(OnCellFloor(at));
        // out of the pocket (x > 155.8), on the main floor west of the partition (x about 155)
        CHECK(at.x < kCellFloor[2].minX);
        CHECK(kCellFloor[0].Contains(at) && at.x <= 155.f - 1.5f);
        // a group in the doorway does not pull him (R-1-A m2: down to level 21; level 20 is 0.09 yd short of the
        // door point, so one step inside pulls him); the old spot (150.0, 45.5) held only from level 24
        CHECK(Near(AggroRadiusYd(24), 13.f) && Near(AggroRadiusYd(kFinderMinLevel), 17.f));
        CHECK(DungeonKit::Distance(at, kCellDoor) > AggroRadiusYd(kDoorSafeLevel) + 1.f);
        CHECK(DungeonKit::Distance(at, kCellDoor) > AggroRadiusYd(kFinderMinLevel));
        CHECK(DungeonKit::Distance(Vec2{ 150.f, 45.5f }, kCellDoor) < AggroRadiusYd(23));
        CHECK(kFinderMinLevel < kDoorSafeLevel && kDoorSafeLevel <= kBossLevel);
        // he faces the door
        CHECK(Near(kSpawn.o, DungeonKit::BearingTo(at, kCellDoor), 0.01f));
        CHECK(Near(kSpawn.z, kCellFloorZ));
        // the stock spot was in the pocket (the reason for section 7 #18)
        CHECK(StockadeRework::kBruegalSpawnGuid == kSpawnGuid);
        // the shared header's spot is this one (F-1c owns that line)
        CHECK(Near(StockadeRework::kBruegalSpawn.XY(), kSpawn.XY()) && Near(StockadeRework::kBruegalSpawn.z, kSpawn.z)
            && Near(StockadeRework::kBruegalSpawn.o, kSpawn.o));
    }
}

int main()
{
    TestSpells();
    TestTags();
    TestBeats();
    TestHeroicTimeline();
    TestChain();
    TestSnap();
    TestFloor();
    TestHaymakerPool();
    TestShank();
    TestNumbers();
    TestSpawn();
    return Report("stockade_bruegal_test");
}
