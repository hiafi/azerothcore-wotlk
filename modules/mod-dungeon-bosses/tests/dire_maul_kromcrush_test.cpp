// Host tests for KromcrushLogic.h (Dire Maul D14, Captain Kromcrush 14325): the spell slice, the squad copies, texts
// and G1-N's drill tags; the tuning against the Build spec (docs/dungeons/dire-maul-3-north.md CK1-CK9) and the
// handoff's digest; the squad's four ranks (s7 #27 A: 19 copies 30 to 60 yd behind him) and the call order; who hears
// which order; the heroic standing orders (Shields 50/60/70, the chase's speed and its technical ceiling, the standing
// Smash's clock and floor); the Temper; the favor (CK8: all 19 dead and at or under 10%) and the damage clamp; rule
// 18's squad totals; Da Court's round 3 and final round (MOVE_KROMCRUSH_ORDERS: the waves, the orders, the Reavers'
// spots, the shapes, the clock 19.5 / 29.5 / 12 s); the file pins (NoAssist in both AIs, the slot, rule 47, the Yield
// helper, the move's registration, no removed cooldown API).
#include "../src/DireMaul/KromcrushLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulKromcrush;
using DungeonKit::Distance;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    std::size_t Count(std::string const& text, char const* what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
            ++n;
        return n;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // A deterministic spread of picks (a linear congruential walk).
    struct Walk
    {
        std::uint32_t state = 12345u;

        std::size_t operator()(std::size_t n)
        {
            state = state * 1103515245u + 12345u;
            return n ? std::size_t((state >> 8) % n) : 0;
        }
    };

    void TestIds()
    {
        CHECK(kSpellSlice.first == 218200 && kSpellSlice.last == 218269);
        CHECK(SPELL_ORDER_SHIELDS == kSpellSlice.first);
        // 218200-218237 his and the squad's, 218238-218239 unused, 218240-218251 Da Court.
        CHECK(SPELL_SMASH_SIGN_STANDING == 218237 && SPELL_COURT_STOMP_HIT == 218240);
        CHECK(SPELL_COURT_SPLIT_LOOK - SPELL_ORDER_SHIELDS + 1 - 2 == kSpellCount);
        for (std::uint32_t id = SPELL_ORDER_SHIELDS; id <= SPELL_COURT_SPLIT_LOOK; ++id)
            CHECK(kSpellSlice.Contains(id));
        // D14's creatures 301710-301715 (301716-301729 spare).
        CHECK(NPC_SQUAD_CAPTAIN == 301710 && NPC_SQUAD_REAVER == 301711 && NPC_SQUAD_MASTIFF == 301712);
        CHECK(NPC_SQUAD_MAGE_LORD == 301713 && NPC_COURT_REAVER == 301714 && NPC_BURNING_PATCH == 301715);
        for (std::size_t k = 0; k < kKindCount; ++k)
        {
            Kind out = Kind::Mastiff;
            CHECK(KindOfEntry(EntryOf(Kind(k)), out) && out == Kind(k));
            CHECK(IsSquadEntry(EntryOf(Kind(k))));
        }
        CHECK(!IsSquadEntry(NPC_COURT_REAVER) && !IsSquadEntry(NPC_BURNING_PATCH) && !IsSquadEntry(NPC_STOCK_REAVER));
        CHECK(IsOgre(Kind::Captain) && IsOgre(Kind::Reaver) && IsOgre(Kind::MageLord) && !IsOgre(Kind::Mastiff));
        // The slot, its section and his favor (S0's contract).
        CHECK(DireMaulRework::NPC_KROMCRUSH == 14325 && NPC_KROMCRUSH == 14325);
        CHECK(DireMaulRework::BOSS_KROMCRUSH == 13);
        CHECK(DireMaulRework::SectionOf(DireMaulRework::BOSS_KROMCRUSH) == DireMaulRework::SECTION_NORTH);
        CHECK(DireMaulRework::FavorOfSlot(DireMaulRework::BOSS_KROMCRUSH) == DireMaulRework::FAVOR_KROMCRUSH);
        CHECK(DireMaulRework::kYieldChests[DireMaulRework::FAVOR_KROMCRUSH]
            == DireMaulRework::GO_YIELD_CHEST_KROMCRUSH);
        // Texts: 0-based, groups 0-4 stock.
        CHECK(SAY_AGGRO == 0 && SAY_CALL == 1 && SAY_WP69_STOCK == 4 && SAY_SHIELDS == 5 && SAY_SMASH == 7);
        CHECK(SAY_STOPPED == 8 && SAY_NOT_CALLED == 11 && SAY_YIELD == 13 && SAY_DEATH == 14 && SAY_SUIT_JOKE == 15);
        CHECK(SAY_COURT_AGAIN == 16 && SAY_COURT_BACKWARDS == 17 && SAY_COURT_STOMP == 18 && SAY_COURT_CHARGE == 21);
        // G1-N's tags (STAGE-G1-N-REPORT.md: Kromcrush 588-595, Da Court 633-636).
        std::uint32_t const tags[] = { kTagSmash, kTagFlamestrike, kTagMortalCleave, kTagLittleOne, kTagSquadCleave,
            kTagShout, kTagFlamePatch, kTagOrder, kTagCourtStomp, kTagCourtCloseIn, kTagCourtSplit, kTagCourtCharge };
        for (std::size_t i = 0; i < 8; ++i)
            CHECK(tags[i] == 588 + i);
        for (std::size_t i = 8; i < 12; ++i)
            CHECK(tags[i] == 633 + (i - 8));
        for (std::uint32_t tag : tags)
            CHECK(tag >= 550 && tag <= 639);
    }

    void TestTuning()
    {
        // s3.6 health
        CHECK(Tune::kBossHealthNormal == 140000 && Tune::kBossHealthHeroic == 225000);
        CHECK(Tune::kSquadHealthNormal[0] == 8000 && Tune::kSquadHealthNormal[2] == 2500);      // R1 B
        CHECK(Tune::kSquadHealthHeroic[1] == 12000 && Tune::kSquadHealthHeroic[3] == 10000);
        // CK1, CK2
        CHECK(Tune::kCallFirstMs == 10000 && Tune::kCallEveryMs == 30000 && Tune::kRunIntoYd == 8.f);
        // CK3-CK5 orders
        CHECK(Tune::kOrderFirstMs == 14000 && Tune::OrderEveryMs(false) == 15000 && Tune::OrderEveryMs(true) == 10000);
        CHECK(Tune::OrderCastMs(false) == 2500 && Tune::OrderCastMs(true) == 2000);
        CHECK(Tune::kShieldsMs == 8000 && Tune::kShieldsPct == 50.f && Tune::kChaseMs == 8000);
        CHECK(Tune::kChaseSpeedPct == 50.f && Tune::kChaseBlowNormalPct == 30.f && Tune::kChaseBlowHeroicPct == 40.f);
        CHECK(Tune::kSmashWindUpMs == 2000 && Tune::kSmashYd == 8.f);
        CHECK(Tune::kSmashNormalPct == 50.f && Tune::kSmashHeroicPct == 70.f && Tune::kFlamestrikeYd == 6.f);
        // CK6
        CHECK(Tune::kCleaveFirstMs == 8000 && Tune::kCleaveEveryMs == 12000 && Tune::kCleaveCastMs == 2000);
        CHECK(Tune::kCleaveYd == 8.f && Tune::kCleaveAngleDeg == 90.f && Tune::kWoundMs == 5000);
        CHECK(Tune::kCleaveNormalPct == 50.f && Tune::kCleaveHeroicPct == 70.f);
        // CK7, CK8
        CHECK(Tune::kTemperPct == 5.f && Tune::kTemperMaxStacks == 12);
        CHECK(Tune::kYieldPct == 10.f && Tune::kHoldPct == 12.f && Tune::kHoldPct > Tune::kYieldPct);
        // CK9
        CHECK(Tune::kDarkStrikeNormalPct == 25.f && Tune::kDarkStrikeHeroicPct == 35.f);
        CHECK(Tune::kRendNormalPct == 3.f && Tune::kRendHeroicPct == 4.f && Tune::kRendMs == 10000);
        CHECK(Tune::kFrostboltNormalPct == 30.f && Tune::kFrostboltHeroicPct == 50.f);
        CHECK(Tune::kShadowShockPct == 60.f && Tune::kShoutYd == 10.f && Tune::kReaverCleavePct == 60.f);
        CHECK(Tune::kPackPct == 10.f && Tune::kFireBlastPct == 30.f && Tune::kPatchPct == 20.f);
        CHECK(Tune::kPatchMs == 15000);
        // Rule 53: every warning at least 1.5 s; a normal failure at 50% or more.
        for (std::uint32_t ms : { Tune::OrderCastMs(true), Tune::kSmashWindUpMs, Tune::kCleaveCastMs,
                 Tune::kShoutCastMs, Tune::kReaverCleaveCastMs, Tune::kFlamestrikeWarnMs, Court::kLiveMs })
            CHECK(ms >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kSmashNormalPct >= 50.f && Tune::kCleaveNormalPct >= 50.f);
        // Heroic at least normal (rule: heroic to 11).
        CHECK(Tune::kSmashHeroicPct >= Tune::kSmashNormalPct && Tune::kCleaveHeroicPct >= Tune::kCleaveNormalPct);
        CHECK(Tune::kRendHeroicPct >= Tune::kRendNormalPct && Tune::kDarkStrikeHeroicPct >= Tune::kDarkStrikeNormalPct);
        for (std::size_t k = 0; k < kKindCount; ++k)
            CHECK(Tune::kSquadHealthHeroic[k] > Tune::kSquadHealthNormal[k]);
        // NextDue (RB-17)
        CHECK(NextDue(10000, 15000, 12000) == 25000 && NextDue(10000, 15000, 40000) == 47500);
    }

    void TestSquad()
    {
        std::vector<SquadSlot> const layout = SquadLayout();
        CHECK(layout.size() == kSquadSize && kSquadSize == 19);
        std::array<std::size_t, kKindCount> kinds{};
        std::array<std::size_t, kGroupCount> sizes{};
        for (SquadSlot const& s : layout)
        {
            ++kinds[std::size_t(s.kind)];
            ++sizes[s.group];
            // Each rank 30 + 10 g yd behind him (+x), on the corridor's line, 3 yd apart.
            CHECK(Near(s.at.x - kHome.x, kRankBehindYd[s.group]));
            CHECK(std::fabs(s.at.y - kHome.y) <= kMemberSpacingYd * 2.5f + 0.01f);
            CHECK(s.z == kRankZ[s.group]);
        }
        CHECK(sizes[0] == 6 && sizes[1] == 5 && sizes[2] == 4 && sizes[3] == 4);
        CHECK(kinds[std::size_t(Kind::Captain)] == 6 && kinds[std::size_t(Kind::Reaver)] == 5);
        CHECK(kinds[std::size_t(Kind::Mastiff)] == 7 && kinds[std::size_t(Kind::MageLord)] == 1);
        // "All twelve ogres" (CK7): the Temper's cap.
        CHECK(kinds[0] + kinds[1] + kinds[3] == Tune::kTemperMaxStacks);
        // Members of a rank 3 yd apart, centered on his line.
        for (std::size_t i = 1; i < layout.size(); ++i)
            if (layout[i].group == layout[i - 1].group)
                CHECK(Near(Distance(layout[i].at, layout[i - 1].at), kMemberSpacingYd));
        CHECK(Near(layout[0].at.y, kHome.y - 7.5f));
        // The run-into radius keeps the tank spot (the hall's mouth, 17 yd or more from rank 1) clear.
        CHECK(Tune::kRunIntoYd < 17.f);
        // CK1 the call order: the first group not in the fight.
        std::array<bool, kGroupCount> inFight{ { false, false, false, false } };
        CHECK(NextGroupToCall(inFight) == 0);
        inFight[0] = true;
        inFight[2] = true;      // group 3 pulled early (CK2)
        CHECK(NextGroupToCall(inFight) == 1);
        inFight[1] = true;
        CHECK(NextGroupToCall(inFight) == 3);
        inFight[3] = true;
        CHECK(NextGroupToCall(inFight) == -1);
        // Rule 18: the squad's totals.
        CHECK(GroupHealth(0, false) == 26000 && GroupHealth(1, false) == 23500);
        CHECK(GroupHealth(2, false) == 32000 && GroupHealth(3, false) == 30000);
        CHECK(GroupHealth(2, true) == 48000 && GroupHealth(3, true) == 46000);
        CHECK(SquadHealth(false) == 111500 && SquadHealth(true) == 170000);
        CHECK(GroupHealth(kGroupCount, false) == 0);
        // R1 B: bots (half the spec's 2,900 / 4,625 at 0.85) kill each group inside the 30 s call gap with about 15%
        // to spare, so a group is down before the next is called.
        float const gapS = float(Tune::kCallEveryMs) / 1000.f;
        for (bool heroic : { false, true })
        {
            float const bots = (heroic ? 4625.f : 2900.f) * 0.85f / 2.f;
            for (std::size_t g = 0; g < kGroupCount; ++g)
                CHECK(float(GroupHealth(g, heroic)) / bots * 1.15f <= gapS);
        }
    }

    void TestOrders()
    {
        CHECK(OrderAt(0) == Order::Shields && OrderAt(1) == Order::Chase && OrderAt(2) == Order::Smash);
        CHECK(OrderAt(3) == Order::Shields && OrderAt(7) == Order::Chase);
        // Who hears: Mastiffs only the chase; the Mage-Lord all three (Smash 'Em is his Flamestrike).
        CHECK(!Hears(Kind::Mastiff, Order::Shields) && Hears(Kind::Mastiff, Order::Chase));
        CHECK(!Hears(Kind::Mastiff, Order::Smash));
        for (Kind k : { Kind::Captain, Kind::Reaver, Kind::MageLord })
            for (std::size_t o = 0; o < kOrderCount; ++o)
                CHECK(Hears(k, Order(o)));
        for (std::size_t o = 0; o < kOrderCount; ++o)
        {
            Order out = Order::Shields;
            CHECK(OrderOfSpell(OrderSpell(Order(o), false), out) && out == Order(o));
            CHECK(OrderOfSpell(OrderSpell(Order(o), true), out) && out == Order(o));
            CHECK(OrderSign(Order(o)) >= SPELL_SIGN_SHIELDS && OrderSign(Order(o)) <= SPELL_SIGN_SMASH);
            CHECK(OrderText(Order(o)) == SAY_SHIELDS + o);
        }
        Order dummy = Order::Shields;
        CHECK(!OrderOfSpell(SPELL_MORTAL_CLEAVE, dummy) && !OrderOfSpell(SPELL_SMASH_BAR, dummy));
        // CK3 Shields: normal 50; heroic standing 50, 60, 70, then held at the cap.
        CHECK(ShieldsPct(false, 0) == 0.f && ShieldsPct(false, 1) == 50.f && ShieldsPct(false, 4) == 50.f);
        CHECK(ShieldsPct(true, 1) == 50.f && ShieldsPct(true, 2) == 60.f && ShieldsPct(true, 3) == 70.f);
        CHECK(ShieldsPct(true, 9) == Tune::kShieldsHeroicCapPct);
        // CK4 the chase: normal 50; heroic 50, 75, 100 ... to the 300% technical ceiling (rule 48).
        CHECK(ChaseSpeedPct(false, 0) == 0.f && ChaseSpeedPct(false, 3) == 50.f);
        CHECK(ChaseSpeedPct(true, 1) == 50.f && ChaseSpeedPct(true, 2) == 75.f && ChaseSpeedPct(true, 3) == 100.f);
        CHECK(ChaseSpeedPct(true, 11) == 300.f && !ChaseSpeedCeilingReached(11));
        CHECK(ChaseSpeedPct(true, 12) == 300.f && ChaseSpeedCeilingReached(12));
        CHECK(!ChaseSpeedCeilingReached(0));
        // CK5 heroic standing Smash: 12 s, 3 s sooner a landing, 3 s technical floor.
        CHECK(SmashStandingMs(0) == 0 && SmashStandingMs(1) == 12000 && SmashStandingMs(2) == 9000);
        CHECK(SmashStandingMs(3) == 6000 && SmashStandingMs(4) == 3000 && SmashStandingMs(10) == 3000);
        CHECK(SmashStandingMs(50) >= Tune::kSmashWindUpMs);
    }

    void TestTemperAndFavor()
    {
        CHECK(TemperStacks(0) == 0 && TemperStacks(5) == 5 && TemperStacks(15) == 12);
        CHECK(Near(TemperMult(0), 1.f) && Near(TemperMult(4), 1.2f) && Near(TemperMult(12), 1.6f));
        CHECK(Near(TemperMult(30), 1.6f));
        // CK8: all 19 dead and at or under 10%.
        CHECK(DecideFavor(0, 10.f) == FavorVerdict::Yield && DecideFavor(0, 3.f) == FavorVerdict::Yield);
        CHECK(DecideFavor(0, 10.5f) == FavorVerdict::Fight && DecideFavor(1, 5.f) == FavorVerdict::Fight);
        CHECK(DecideFavor(19, 100.f) == FavorVerdict::Fight);
        // The clamp: squad standing, he can die; squad down, a hit never kills (the yield is the next tick's).
        CHECK(ClampedDamage(100, 50, 1) == 100 && ClampedDamage(10, 50, 0) == 10);
        CHECK(ClampedDamage(100, 50, 0) == 49 && ClampedDamage(100, 1, 0) == 0);
        // F-1e (R16): each rank's early-pull spot reaches that rank and no rank behind it (the ranks in front are in
        // the fight already: the next waiting rank is always the first not in it, and run-into skips called members).
        std::vector<SquadSlot> const layout = SquadLayout();
        for (std::size_t g = 0; g < kGroupCount; ++g)
        {
            Vec2 const spot = RankPullSpot(g);
            bool reachesOwn = false;
            bool reachesLater = false;
            for (SquadSlot const& slot : layout)
                if (DungeonKit::Distance(spot, slot.at) <= Tune::kRunIntoYd)
                {
                    if (slot.group == g)
                        reachesOwn = true;
                    else if (slot.group > g)
                        reachesLater = true;
                }
            CHECK(reachesOwn && !reachesLater);
            CHECK(DungeonKit::Distance(spot, kHome) < kRankBehindYd[g]);
        }
    }

    void TestCourt()
    {
        using namespace Court;
        using Court::Order;         // not the fight's orders (DireMaulKromcrush::Order)
        using Court::kOrderCount;
        // The waves (args.beat).
        CHECK(WaveOf(kBeatWaveOne).reavers == 3 && WaveOf(kBeatWaveOne).replay);
        CHECK(WaveOf(kBeatWaveTwo).reavers == 5 && WaveOf(kBeatWaveTwo).replay);
        CHECK(WaveOf(kBeatFinalRound).reavers == 3 && !WaveOf(kBeatFinalRound).replay);
        CHECK(WaveOf(0).reavers == 3 && WaveOf(7).replay);
        // The clock: the move's return values (the report's FINAL header quotes them).
        Clock const one = ClockOf(3, true);
        Clock const two = ClockOf(5, true);
        Clock const fin = ClockOf(3, false);
        CHECK(one.firstStart == kJumpMs && one.firstLast == 10000 && one.replayYell == 11000);
        CHECK(one.replayLast == 17500 && one.jumpOut == 18500 && one.total == 19500);
        CHECK(two.firstLast == 16000 && two.replayLast == 27500 && two.total == 29500);
        CHECK(fin.firstLast == 10000 && fin.replayYell == 0 && fin.total == 12000);
        // The final round's strikes on beats 6, 7 and 8 (t 6, 8 and 10 s; beats 2 s apart from t 0 = beat 3).
        std::vector<DungeonKit::PunchTimes> const strikes = DungeonKit::ComboTimeline(FirstChainTiming(), 3);
        CHECK(strikes.size() == 3);
        CHECK(kJumpMs + strikes[0].strikeAt == 6000 && kJumpMs + strikes[1].strikeAt == 8000);
        CHECK(kJumpMs + strikes[2].strikeAt == 10000);
        for (DungeonKit::PunchTimes const& p : strikes)
            CHECK(p.strikeAt - p.liveFrom == kLiveMs);
        // The replay order.
        CHECK(ReplayOrder(3, false) == std::vector<std::size_t>({ 0, 1, 2 }));
        CHECK(ReplayOrder(3, true) == std::vector<std::size_t>({ 2, 1, 0 }));
        // The orders: three different on a wave of three; all four and one repeat (never a 2nd Charge) on five.
        Walk walk;
        for (std::uint32_t run = 0; run < 400; ++run)
        {
            std::uint32_t const count = run % 2 ? 5 : 3;
            std::vector<Order> const orders = PickOrders(count, std::ref(walk));
            CHECK(orders.size() == count);
            std::set<Order> kinds(orders.begin(), orders.end());
            std::size_t charges = 0;
            for (Order o : orders)
                charges += o == Order::Charge ? 1 : 0;
            CHECK(charges <= 1);
            CHECK(kinds.size() == (count == 3 ? 3u : 4u));
            // The spots: inside the circle, Charge on the edge facing the middle, the rest within 12 yd, 10 yd apart.
            Vec2 const center{ 700.f, 480.f };
            std::vector<ReaverSpot> const spots = PlaceReavers(center, orders, std::ref(walk));
            CHECK(spots.size() == count);
            for (std::size_t i = 0; i < spots.size(); ++i)
            {
                ReaverSpot const& s = spots[i];
                CHECK(s.order == orders[i]);
                float const d = Distance(center, s.at);
                if (s.order == Order::Charge)
                {
                    CHECK(Near(d, kCircleYd - kEdgeInsetYd, 0.05f));
                    CHECK(Near(Distance(DungeonKit::Advance(s.at, s.facing, d), center), 0.f, 0.05f));
                    Vec2 const end = ChargeEnd(s, center);
                    CHECK(Near(Distance(s.at, end), 2.f * (kCircleYd - kEdgeInsetYd), 0.1f));
                    CHECK(ShapesOf(s, center).size() == 1);
                    continue;
                }
                CHECK(d <= kLandWithinYd + 0.01f);
                // Rule 44: every inner shape's reach stays inside the circle (Stomp, Split).
                if (s.order == Order::Stomp)
                    CHECK(d + kStompYd <= kCircleYd);
                if (s.order == Order::Split)
                    CHECK(d + kSplitYd <= kCircleYd);
                CHECK(ShapesOf(s, center).size() == (s.order == Order::Split ? 2u : 1u));
                for (std::size_t j = 0; j < i; ++j)
                    if (spots[j].order != Order::Charge)
                        CHECK(Distance(spots[j].at, s.at) >= kLandApartYd - 0.01f);
            }
        }
        // No floor anywhere: the inner Reavers fall back to a 9 yd ring (five 10.6 yd apart).
        std::vector<Order> const five{ Order::Stomp, Order::CloseIn, Order::Split, Order::Stomp, Order::Split };
        std::vector<ReaverSpot> const ring = PlaceReavers({ 0.f, 0.f }, five, std::ref(walk),
            [](Vec2) { return false; });
        for (std::size_t i = 0; i < ring.size(); ++i)
        {
            CHECK(Near(Distance({ 0.f, 0.f }, ring[i].at), 9.f, 0.05f));
            for (std::size_t j = 0; j < i; ++j)
                CHECK(Distance(ring[i].at, ring[j].at) >= kLandApartYd);
        }
        // Order names, tags, hits, signs and yells line up.
        for (std::size_t o = 0; o < kOrderCount; ++o)
        {
            CHECK(OrderTag(Order(o)) == kTagCourtStomp + o);
            CHECK(OrderHitSpell(Order(o)) == SPELL_COURT_STOMP_HIT + o);
            CHECK(OrderSignSpell(Order(o)) == SPELL_COURT_SIGN_STOMP + o);
            CHECK(OrderText(Order(o)) == SAY_COURT_STOMP + o);
        }
        CHECK(std::string(OrderYell(Order::CloseIn)) == "Close in!");
        // The hard mode rule: a beat that hits is 90%, at or above heroic Smash's 70%.
        CHECK(kHitPctHardMode == 90.f && kHitPctHardMode >= Tune::kSmashHeroicPct);
        CHECK(kBoundYd < kCircleYd && kSplitAngleDeg == 60.f && kChargeWidthYd == 8.f);
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_captain_kromcrush_rework.cpp");
        std::string const court = ReadSource("kromcrush_court_move.cpp");
        CHECK(!boss.empty() && !court.empty());
        // Rule 29 / LESSONS L1 in both UpdateAIs (his and the squad's).
        CHECK(Count(boss, "DireMaulRework::NoAssist(me);") >= 2);
        CHECK(Contains(boss, "BossAI(creature, BOSS_KROMCRUSH)"));
        CHECK(Contains(boss, "ArenaFor(BOSS_KROMCRUSH), LeashOptions(kKey)"));
        CHECK(Contains(boss, "SetFullHealth()"));                       // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "Yield(me, BOSS_KROMCRUSH, spec)"));       // rule 58: the KT-DM helper only
        CHECK(Contains(boss, "YieldedTick(me)"));
        CHECK(!Contains(boss, "UpdateEncounterState"));                 // the instance credits a yield
        CHECK(!Contains(boss, "SetHardModeLoot"));                      // rule 1: never his
        CHECK(!Contains(boss, "SummonGameObject(DireMaulRework::GO_YIELD_CHEST"));
        CHECK(Contains(boss, "void AddSC_boss_captain_kromcrush_rework()"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(boss_captain_kromcrush_rework,"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_kromcrush_squad_rework,"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"kromcrush\""));
        CHECK(Contains(boss, "RegisterKromcrushCourtMove();"));
        CHECK(Contains(court, "RegisterHenchmanMove(DireMaulHenchmen::MOVE_KROMCRUSH_ORDERS, KromcrushOrders)"));
        CHECK(Contains(court, "void KromcrushCourtCancel(Creature* owner)"));
        // Wings apart (ruling 12): the move reads no instance data and no other boss.
        CHECK(!Contains(court, "GetData("));
        CHECK(!Contains(court, "BOSS_ALZZIN") && !Contains(court, "BOSS_IMMOLTHAR"));
        // The upstream SpellHistory port: no removed cooldown API in either file.
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown",
                 "ProhibitSpellSchool", "GetSpellCooldownMap" })
        {
            CHECK(!Contains(boss, api));
            CHECK(!Contains(court, api));
        }
        // The S0 list names this file.
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_captain_kromcrush_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestSquad();
    TestOrders();
    TestTemperAndFavor();
    TestCourt();
    TestFilePins();
    return Report("dire_maul_kromcrush_test");
}
