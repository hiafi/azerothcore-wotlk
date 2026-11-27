// Host tests for LostDwarvesLogic.h (Uldaman D2, the Lost Dwarves: Baelog 6906, Eric 6907, Olaf 6908; SP LD1-LD8,
// handoff section 3.5 D2, section 7 #11 A, #12 A, #24 A, #26 (b) A): the spells in the slice, the swap order and
// timer (KT-U's SwapClock with the dwarves' order and periods), the swap yells, the pool's health, the cone's step
// choice (KT-U's BestCover on Olaf's numbers), the plays by who stands out back, Eric's lap bearing, Olaf's spot beside
// the active dwarf, the Over the Top shadow, the Guard's cut, the picks, the beat clocks, the room ends.
// HandOverThreat, the pool's sync and the swap itself are engine code (syn.sh compiles them; the playtest list has
// them).
#include "../src/Uldaman/LostDwarvesLogic.h"
#include "DungeonKitLightLogic.h"
#include "DungeonKitSwapLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

using namespace UldamanDwarves;
using DungeonKit::Vec2;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    float Deg(float rad)
    {
        return rad * 180.f / DungeonKit::kPi;
    }

    void TestSpellsInTheSlice()
    {
        CHECK(kSpellSlice.first == 214780 && kSpellSlice.last == 214819);
        CHECK(SPELL_SWITCH_VIKING == 214780 && SPELL_CHARGE_HIT == 214780 + kSpellCount - 1);
        std::vector<std::uint32_t> const all{ SPELL_SWITCH_VIKING, SPELL_STRIKE_HEROIC, SPELL_SHIELD_SLAM_HEROIC,
            SPELL_ARROW_VOLLEY_HIT, SPELL_ARROW_VOLLEY_LOOK, SPELL_HEADBUTT_LAPS_HIT, SPELL_HEADBUTT_CHARGE_LOOK,
            SPELL_HEADBUTT_IMPACT_LOOK, SPELL_OLAFS_GUARD, SPELL_GUARD_RAISE_LOOK, SPELL_SHIELD_BASH,
            SPELL_SHIELDED_OFF,
            SPELL_CALL_SHIELD_BOUNCE, SPELL_CALL_OVER_THE_TOP, SPELL_CALL_PIN_AND_CHARGE, SPELL_DAZED,
            SPELL_SHIELD_BOUNCE_HIT, SPELL_SHIELD_BOUNCE_LOOK, SPELL_OVER_THE_TOP_HIT, SPELL_OVER_THE_TOP_LOOK,
            SPELL_PIN,
            SPELL_PIN_HIT, SPELL_CHARGE_HIT };
        CHECK(all.size() == kSpellCount);
        std::set<std::uint32_t> const unique(all.begin(), all.end());
        CHECK(unique.size() == all.size());
        for (std::uint32_t id : all)
            CHECK(kSpellSlice.Contains(id));
        // the stock kit is cast, never copied into the slice (rule 16)
        CHECK(!kSpellSlice.Contains(SPELL_STOCK_STRIKE) && !kSpellSlice.Contains(SPELL_STOCK_SHIELD_SLAM)
            && !kSpellSlice.Contains(SPELL_STOCK_RUSHING_CHARGE));
        // the tags sit in the drill's Lost Dwarves block (20-39)
        for (DrillTag const& t : kDrillTags)
            CHECK(t.tag >= 20 && t.tag <= 39);
        CHECK(TAG_PIN_CHARGE >= 20 && TAG_PIN_CHARGE <= 39);
    }

    // LD1: Olaf, Baelog, Eric, around again; 20 s (heroic 15 s); the outgoing dwarf yells the next one's name.
    void TestSwapOrderAndTimer()
    {
        CHECK(kRotation[0] == Dwarf::Olaf && kRotation[1] == Dwarf::Baelog && kRotation[2] == Dwarf::Eric);
        CHECK(NextOf(Dwarf::Olaf) == Dwarf::Baelog && NextOf(Dwarf::Baelog) == Dwarf::Eric
            && NextOf(Dwarf::Eric) == Dwarf::Olaf);
        // "Your turn, Baelog!" is Olaf's; "Your turn, Eric!" Baelog's; "Your turn, Olaf!" Eric's (SP Text)
        CHECK(SwapTextOf(Dwarf::Olaf) == SAY_OLAF_SWAP && SwapTextOf(Dwarf::Baelog) == SAY_BAELOG_SWAP
            && SwapTextOf(Dwarf::Eric) == SAY_ERIC_SWAP);
        CHECK(Tune::kSwapEveryMs.normal == 20000 && Tune::kSwapEveryMs.heroic == 15000);
        for (bool heroic : { false, true })
        {
            std::uint32_t const period = Tune::kSwapEveryMs(heroic);
            DungeonKit::SwapClock c(kDwarfCount, period, 0, Tune::kSwapCallAheadMs);
            CHECK(kRotation[c.Active()] == Dwarf::Olaf);
            std::vector<Dwarf> seen{ kRotation[c.Active()] };
            std::uint32_t t = 0;
            std::vector<std::uint32_t> swapsAt;
            std::vector<std::uint32_t> callsAt;
            for (int step = 0; step < 6 * 1000 && swapsAt.size() < 4; ++step)
            {
                t += 50;
                std::uint8_t const ev = c.Advance(50);
                if (ev & DungeonKit::SwapClock::kCall)
                    callsAt.push_back(t);
                if (ev & DungeonKit::SwapClock::kSwap)
                {
                    swapsAt.push_back(t);
                    c.Commit();
                    seen.push_back(kRotation[c.Active()]);
                }
            }
            CHECK((seen == std::vector<Dwarf>{ Dwarf::Olaf, Dwarf::Baelog, Dwarf::Eric, Dwarf::Olaf, Dwarf::Baelog }));
            CHECK(swapsAt.size() == 4 && swapsAt[0] == period && swapsAt[1] == 2 * period);
            CHECK(callsAt.size() >= 4 && callsAt[0] == period - Tune::kSwapCallAheadMs);
            // the outgoing dwarf's yell names the incoming one
            for (std::size_t k = 0; k + 1 < seen.size(); ++k)
                CHECK(NextOf(seen[k]) == seen[k + 1]);
        }
        // a held swap (a play in progress) goes ahead after the hold at most
        DungeonKit::SwapClock held(kDwarfCount, Tune::kSwapEveryMs.heroic);
        CHECK(held.Advance(Tune::kSwapEveryMs.heroic) & DungeonKit::SwapClock::kSwap);
        held.Advance(Tune::kSwapMaxHoldMs);
        CHECK(held.SwapDue() && held.OverdueMs() >= Tune::kSwapMaxHoldMs);
    }

    // One pool (s3.6, s7 #1 A): each body carries the whole pool (the template), 105,005 normal.
    void TestPoolHealth()
    {
        std::uint32_t const engine = static_cast<std::uint32_t>(std::ceil(
            UldamanRework::kBaseHealthWarrior39 * UldamanRework::HealthModifier::kLostDwarves));
        CHECK(engine == UldamanRework::Health::kLostDwarvesPool.normal);
        CHECK(UldamanRework::Health::kLostDwarvesPool.normal == 105005);
        CHECK(UldamanRework::Health::kLostDwarvesPool.heroic == 400000);
    }

    // LD4: the cone (120 degrees, 10 yd) turns toward the most players within its reach (KT-U BestCover).
    void TestGuardStepChoice()
    {
        CHECK(Tune::kGuardDeg == 120.f && Tune::kGuardYd == 10.f);
        CHECK(Tune::kGuardTurnEveryMs == 8000 && Tune::kGuardTurnMs == 2000 && Tune::kGuardPulseMs == 2000);
        Vec2 const olaf{ 0.f, 0.f };
        // three players to the north (+x), one to the west (+y), one 20 yd east (out of reach)
        std::vector<Vec2> const players{ { 5.f, 1.f }, { 6.f, -1.f }, { 4.f, 0.f }, { 0.f, 6.f }, { 0.f, -20.f } };
        DungeonKit::CoverPick const pick = DungeonKit::BestCover(olaf, players, Tune::kGuardDeg, Tune::kGuardYd, 0.f);
        CHECK(pick.count == 4);     // the north three and the west one fit one 120 degree cone
        // nobody in reach: the cone stays
        std::vector<Vec2> const far{ { 30.f, 0.f } };
        DungeonKit::CoverPick const none = DungeonKit::BestCover(olaf, far, Tune::kGuardDeg, Tune::kGuardYd, 1.f);
        CHECK(none.count == 0 && Near(none.bearing, 1.f));
        // the turn is a 2 s step that lands exactly on the pick
        DungeonKit::LightClock clock(0.f, 0.f, 1);
        clock.TurnTo(pick.bearing, Tune::kGuardTurnMs);
        CHECK(clock.Stepping());
        clock.Advance(Tune::kGuardTurnMs / 2);
        CHECK(clock.Stepping());
        clock.Advance(Tune::kGuardTurnMs / 2);
        CHECK(!clock.Stepping() && Near(clock.BearingOf(0), DungeonKit::BeamClock::Wrap(pick.bearing), 0.001f));
        // the damage cut (75% less) and the pulse
        CHECK(GuardCut(1000) == 250 && GuardCut(0) == 0 && GuardCut(3) == 0);
        CHECK(Tune::kGuardBashPct.normal == 15.f && Tune::kGuardBashPct.heroic == 25.f);
        CHECK(Tune::kShieldedOffMs > Tune::kGuardPulseMs);  // the debuff never blinks between pulses
    }

    // LD5: the play of who stands out back; the caller is out back, the active dwarf never in it.
    void TestPlays()
    {
        for (Dwarf active : kRotation)
        {
            PlayPick const pick = PlayFor(active);
            CHECK(pick.play != Play::None);
            CHECK(pick.caller != active);
            CHECK(PlayUses(pick.play, pick.caller));
            CHECK(!PlayUses(pick.play, active));
            for (Dwarf other : kRotation)
                if (other != active)
                    CHECK(PlayUses(pick.play, other));
            CHECK(kSpellSlice.Contains(CallSpellOf(pick.play)));
        }
        CHECK(PlayFor(Dwarf::Baelog).play == Play::ShieldBounce && PlayFor(Dwarf::Baelog).caller == Dwarf::Olaf);
        CHECK(PlayFor(Dwarf::Eric).play == Play::OverTheTop && PlayFor(Dwarf::Eric).caller == Dwarf::Baelog);
        CHECK(PlayFor(Dwarf::Olaf).play == Play::PinAndCharge && PlayFor(Dwarf::Olaf).caller == Dwarf::Eric);
        CHECK(CallTextOf(Play::ShieldBounce) == SAY_OLAF_CALL && CallTextOf(Play::OverTheTop) == SAY_BAELOG_CALL
            && CallTextOf(Play::PinAndCharge) == SAY_ERIC_CALL);
        CHECK(DazedTextOf(Dwarf::Olaf) == EMOTE_OLAF_DAZED && DazedTextOf(Dwarf::Baelog) == EMOTE_BAELOG_DAZED
            && DazedTextOf(Dwarf::Eric) == EMOTE_ERIC_DAZED);
        CHECK(CallSpellOf(Play::None) == 0 && !PlayUses(Play::None, Dwarf::Olaf));
        CHECK(Tune::kPlayFirstMs == 12000 && Tune::kPlayEveryMs == 25000 && Tune::kCallCastMs == 2000);
        CHECK(Tune::kDazedMs == 4000 && Tune::kDazedTakenPct == 25);
        // LD6: three bursts, shown 1.5 s before, 2 s apart
        CHECK(BounceShownAt(0) == 0 && BounceLandsAt(0) == 1500 && BounceShownAt(1) == 2000
            && BounceLandsAt(2) == 5500);
        // every play fits the swap's hold, call included
        for (Play p : { Play::ShieldBounce, Play::OverTheTop, Play::PinAndCharge })
            CHECK(Tune::kCallCastMs + PlayLengthMs(p) <= Tune::kSwapMaxHoldMs);
        CHECK(Tune::kCallCastMs + Tune::kChargeWarnMs + RunMs(Tune::kLapsMaxYd, Tune::kChargeSpeed)
            <= Tune::kSwapMaxHoldMs);
    }

    // LD3, section 7 #26 (b): through the player when 10+ yd, else along the room.
    void TestLapBearing()
    {
        float const along = DegToRad(kLongAxisDeg);
        float const back = DegToRad(kLongAxisDeg + 180.f);
        LapPick p = PickLapBearing(1.f, 12.f, 30.f, 5.f);
        CHECK(Near(p.bearing, 1.f) && Near(p.run, 12.f) && !p.aimed);
        p = PickLapBearing(1.f, 10.f, 30.f, 5.f);       // exactly 10: through the player
        CHECK(!p.aimed);
        p = PickLapBearing(1.f, 6.f, 25.f, 8.f);        // a wall 6 yd away: along the room (the long way that fits)
        CHECK(p.aimed && Near(p.bearing, along) && Near(p.run, 25.f));
        p = PickLapBearing(1.f, 6.f, 8.f, 20.f);
        CHECK(p.aimed && Near(p.bearing, back) && Near(p.run, 20.f));
        p = PickLapBearing(1.f, 6.f, 14.f, 22.f);       // both fit: the longer
        CHECK(p.aimed && Near(p.bearing, back));
        p = PickLapBearing(along + 0.2f, 6.f, 15.f, 15.f);  // a tie: the one nearer the player's bearing
        CHECK(p.aimed && Near(p.bearing, along));
        p = PickLapBearing(back - 0.2f, 6.f, 15.f, 15.f);
        CHECK(p.aimed && Near(p.bearing, back));
        p = PickLapBearing(1.f, 6.f, 4.f, 8.f);         // nothing fits 10: the longest of the three
        CHECK(p.aimed && Near(p.bearing, back) && Near(p.run, 8.f));
        p = PickLapBearing(1.f, 9.f, 4.f, 8.f);
        CHECK(!p.aimed && Near(p.run, 9.f));
        // NAVMESH: from Eric's stock spot only bearings 60-90 run 25+ yd (the long axis is 83)
        CHECK(kLongAxisDeg >= 60.f && kLongAxisDeg <= 90.f);
        CHECK(Tune::kLapsWidthYd == 3.f && Tune::kLapsMinYd == 10.f && Tune::kLapsWarnMs == 1500
            && Tune::kLapsEveryMs == 5000);
        CHECK(Tune::kLapsWallMarginYd >= 2.f);   // rule 47
        // a lap, its warning and its run fit inside the cadence (the next lap starts from the wall)
        CHECK(Tune::kLapsWarnMs + RunMs(Tune::kLapsMaxYd, Tune::kLapsSpeed) <= Tune::kLapsEveryMs);
    }

    // LD4: 5 yd beside the active dwarf, square to its tank line, on the room's side.
    void TestGuardSpot()
    {
        Vec2 const active{ -355.f, 120.f };
        Vec2 const tank{ -350.f, 120.f };       // the tank north of it
        Vec2 const spot = GuardSpot(active, tank);
        CHECK(Near(DungeonKit::Distance(active, spot), Tune::kGuardSideYd, 0.01f));
        // square to the tank line: (spot - active) . (tank - active) == 0
        CHECK(Near((spot.x - active.x) * (tank.x - active.x) + (spot.y - active.y) * (tank.y - active.y), 0.f, 0.01f));
        // on the side of the room's middle (y 126.3 > 120: +y)
        CHECK(spot.y > active.y);
        // no tank: toward the middle
        Vec2 const alone = GuardSpot(active, std::nullopt);
        CHECK(Near(DungeonKit::Distance(active, alone), Tune::kGuardSideYd, 0.01f));
        CHECK(DungeonKit::Distance(alone, kRoomCentroid) < DungeonKit::Distance(active, kRoomCentroid));
        // the tank on top of it, the dwarf on the middle: still 5 yd off
        Vec2 const middle = GuardSpot(kRoomCentroid, kRoomCentroid);
        CHECK(Near(DungeonKit::Distance(kRoomCentroid, middle), Tune::kGuardSideYd, 0.01f));
    }

    // LD7, section 7 #11 A: a 6 yd disc 5 yd behind Olaf, away from Baelog.
    void TestShadow()
    {
        Vec2 const olaf{ -357.f, 132.f };
        Vec2 const baelog{ -352.5f, 112.5f };   // at the east end
        Vec2 const c = ShadowCenter(olaf, baelog);
        CHECK(Near(DungeonKit::Distance(olaf, c), Tune::kShadowBehindYd, 0.01f));
        CHECK(DungeonKit::Distance(baelog, c) > DungeonKit::Distance(baelog, olaf));     // the far side
        Vec2 const same = ShadowCenter(olaf, olaf);
        CHECK(Near(DungeonKit::Distance(olaf, same), Tune::kShadowBehindYd, 0.01f));
        CHECK(DungeonKit::Distance(same, kRoomCentroid) < DungeonKit::Distance(olaf, kRoomCentroid));
        CHECK(Tune::kShadowYd == 6.f && Tune::kOverTopPct == 60.f && Tune::kOverTopWarnMs == 3000);
        CHECK(Tune::kOverTopOuterYd > 42.f);    // the outside covers the whole 22 x 42 yd dish
    }

    void TestPicks()
    {
        for (std::uint32_t roll : { 0u, 1u, 7u, 12345u, 0xFFFFFFu })
        {
            std::vector<std::size_t> const two = PickDistinct(5, 2, roll);
            CHECK(two.size() == 2 && two[0] != two[1] && two[0] < 5 && two[1] < 5);
            CHECK(PickDistinct(5, 2, roll) == two);     // deterministic in the roll
        }
        CHECK(PickDistinct(1, 2, 3).size() == 1 && PickDistinct(0, 2, 3).empty());
        // the tank (any index) can be picked: every index comes up over the rolls
        std::set<std::size_t> seen;
        for (std::uint32_t roll = 0; roll < 50; ++roll)
            for (std::size_t i : PickDistinct(5, Tune::kVolleyTargets, roll))
                seen.insert(i);
        CHECK(seen.size() == 5);
        CHECK(Tune::kVolleyTargets == 2 && Tune::kVolleyYd == 5.f && Tune::kVolleyWarnMs == 2000
            && Tune::kVolleyEveryMs == 6000 && Tune::kVolleyFirstMs == 3000);
    }

    void TestNumbers()
    {
        // SP Build spec, normal / heroic
        CHECK(Tune::kVolleyPct.normal == 35.f && Tune::kVolleyPct.heroic == 45.f);
        CHECK(Tune::kLapsPct.normal == 30.f && Tune::kLapsPct.heroic == 45.f);
        CHECK(Tune::kBouncePct == 45.f && Tune::kChargePct == 45.f && Tune::kPinHitPct == 30.f);
        CHECK(Tune::kHeroicTankHitPct == 10.f);
        CHECK(Tune::kPinMs == 1500 && Tune::kChargeWarnMs == 1500 && Tune::kChargeWidthYd == 3.f);
        CHECK(Tune::kBounceYd == 8.f && Tune::kBounceCount == 3 && Tune::kBounceEveryMs == 2000);
        CHECK(kFactionIdle == 35 && kFactionFight == 14);
        CHECK(kGossipMenuStart == 5300023 && kNpcTextStart == 900030 && kGossipOptionStart == 0);
        // the beat clock never fires twice in a row and never runs ahead of its period
        CHECK(NextDue(6000, 6000, 6000) == 12000);
        CHECK(NextDue(6000, 6000, 20000) == 23000);
        CHECK(RunMs(20.f, 20.f) == 1000 && RunMs(0.f, 20.f) == 50 && RunMs(5.f, 0.f) == 0);
        CHECK(Near(SpeedFor(15.f, 1500), 10.f) && Near(SpeedFor(1.f, 1500), 8.f) && Near(SpeedFor(40.f, 450), 50.f));
        // entries and names
        for (Dwarf d : kRotation)
            CHECK(DwarfOf(EntryOf(d)) == d);
        CHECK(!DwarfOf(6910).has_value());
        CHECK(SpecialtyOf(Dwarf::Olaf) == Specialty::Guard && SpecialtyOf(Dwarf::Baelog) == Specialty::Volley
            && SpecialtyOf(Dwarf::Eric) == Specialty::Laps);
    }

    // The two room ends inside the dish's box (S0), at least 2 yd inside its edges, and the farther one picked.
    void TestRoomEnds()
    {
        UldamanRework::RoomBox const& box = UldamanRework::kDwarvesRoom;
        for (Vec2 const& e : kOutBackEnds)
        {
            CHECK(box.Contains(e.x, e.y, -46.f));
            CHECK(e.x - box.minX >= 2.f && box.maxX - e.x >= 2.f && e.y - box.minY >= 2.f && box.maxY - e.y >= 2.f);
        }
        CHECK(kOutBackEnds[0].y < kOutBackEnds[1].y);     // east (low y), west (high y)
        CHECK(FartherEnd({ -356.f, 140.f }) == 0);          // the fight at the west end: Baelog shoots from the east
        CHECK(FartherEnd({ -353.f, 114.f }) == 1);
        CHECK(box.Contains(kRoomCentroid.x, kRoomCentroid.y, -46.f));
        // the drops at the east tip (NAVMESH) keep 2 yd from the east spot (rule 47)
        for (Vec2 const& drop : { Vec2{ -351.f, 109.f }, Vec2{ -349.f, 111.f }, Vec2{ -354.f, 107.f } })
            CHECK(DungeonKit::Distance(drop, kOutBackEnds[0]) >= 2.f);
        CHECK(Near(Deg(DegToRad(83.f)), 83.f));
    }
}

int main()
{
    TestSpellsInTheSlice();
    TestSwapOrderAndTimer();
    TestPoolHealth();
    TestGuardStepChoice();
    TestPlays();
    TestLapBearing();
    TestGuardSpot();
    TestShadow();
    TestPicks();
    TestNumbers();
    TestRoomEnds();
    return Report("uldaman_dwarves_test");
}
