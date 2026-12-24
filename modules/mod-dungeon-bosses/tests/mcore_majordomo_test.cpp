// Host tests for MajordomoLogic.h (D9, Majordomo Executus): the ids and slices, the wings on the room's floor, the
// shields and what they return, the type timers and who inherits them, the coals, the brands' beats and the kill time
// the numbers add up to.
#include "../src/Kit/DungeonKitLoot.h"
#include "../src/MoltenCore/MajordomoLogic.h"
#include "check.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace McMajordomo;

namespace
{
    constexpr std::uint32_t kTick = 50;

    bool Near(float a, float b, float by = 0.01f)
    {
        return std::fabs(a - b) < by;
    }

    McMajordomo::Living Without(std::initializer_list<std::size_t> dead)
    {
        McMajordomo::Living alive;
        alive.fill(true);
        for (std::size_t const i : dead)
            alive[i] = false;
        return alive;
    }

    std::array<GuardView, kGuards> AtTheirSpots()
    {
        std::array<GuardView, kGuards> guards;
        for (std::size_t i = 0; i < kGuards; ++i)
            guards[i] = { true, false, false, kSpots[i] };
        return guards;
    }

    void TestSlot()
    {
        CHECK(kSlot == SLOT_MAJORDOMO);
        CHECK(kBossEntries[kSlot] == NPC_MAJORDOMO_EXECUTUS);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        CHECK(kHealthPerPlayer[kSlot].normal == 0 && kHealthPerPlayer[kSlot].heroic == 0);  // he is not killed
    }

    void TestIds()
    {
        CHECK(kSpellFirst == SPELL_SHIELD_WHITE && kSpellLast == SPELL_SHADOW_CRASH_LANDS);
        CHECK(kSpellFirst >= kSpellsMajordomo.first && kSpellLast <= kSpellsMajordomo.last);
        for (std::uint32_t npc : { NPC_FLAME_CASTER, NPC_SHADOW_WEAVER })
            CHECK(npc >= kCreaturesMajordomo.first && npc <= kCreaturesMajordomo.last);
        std::set<std::uint32_t> tags;
        for (std::uint32_t tag : { TAG_COALS, TAG_CHARGE, TAG_FLAME_STRIKE, TAG_FLAME_STRIKE_BURN, TAG_SHADOW_CRASH,
            TAG_WHIRLWIND, TAG_HOLY_NOVA, TAG_CARRY, TAG_PARK_NORTH, TAG_PARK_SOUTH })
        {
            CHECK(tag >= kDrillTagsMajordomo.first && tag <= kDrillTagsMajordomo.last);
            tags.insert(tag);
        }
        CHECK(tags.size() == 10);
        std::set<std::uint32_t> entries;
        for (std::uint8_t k = 0; k < KIND_COUNT; ++k)
        {
            CHECK(KindOf(kKinds[k].entry) == Kind(k));
            entries.insert(kKinds[k].entry);
        }
        CHECK(entries.size() == KIND_COUNT);
        CHECK(KindOf(NPC_MAJORDOMO_EXECUTUS) == KIND_COUNT);
        // The Healers die first, the Elites last.
        CHECK(kKinds[KIND_HEALER].killRank > kKinds[KIND_WEAVER].killRank);
        CHECK(kKinds[KIND_WEAVER].killRank > kKinds[KIND_CASTER].killRank);
        CHECK(kKinds[KIND_CASTER].killRank > kKinds[KIND_ELITE].killRank);
    }

    void TestIndex()
    {
        for (std::size_t i = 0; i < kGuards; ++i)
            CHECK(IndexOf(WingAt(i), KindAt(i)) == i);
        CHECK(kGuards == 8);
    }

    // The wings on the floor: nobody mixes at the pull, everyone inside his 40 yd and off the coals.
    void TestRoom()
    {
        DungeonKit::Arena const room = ArenaFor(kSlot);
        Spot const his{ kMajordomoSummonSpot.x, kMajordomoSummonSpot.y };
        CHECK(room.Contains({ kCoals.x, kCoals.y }, kCoalsZ));
        float between = 1.0e9f;
        for (std::size_t i = 0; i < kGuards; ++i)
        {
            CHECK(room.Contains({ kSpots[i].x, kSpots[i].y }, kFloorZ));
            CHECK(YardsSq(kSpots[i], his) < Tune::kSeparationYd * Tune::kSeparationYd);
            CHECK(std::sqrt(YardsSq(kSpots[i], kCoals)) > Tune::kCoalsYd + 10.f);
            for (std::size_t j = 0; j < kGuards; ++j)
                if (WingAt(i) != WingAt(j))
                    between = std::min(between, std::sqrt(YardsSq(kSpots[i], kSpots[j])));
        }
        std::printf("majordomo: the wings' nearest guards stand %.1f yd apart\n", between);
        CHECK(between > Tune::kMixedYd);
        for (std::uint8_t w = 0; w < WING_COUNT; ++w)
        {
            CHECK(room.Contains({ kParks[w].x, kParks[w].y }, kFloorZ));
            CHECK(std::sqrt(YardsSq(kParks[w], kSpots[IndexOf(Wing(w), KIND_HEALER)])) > Tune::kNovaYd + 2.f);
            CHECK(std::sqrt(YardsSq(kParks[w], kCoals)) > Tune::kCoalsYd + Tune::kParkYd);
            for (std::size_t j = 0; j < kGuards; ++j)
                if (WingAt(j) != Wing(w))
                    CHECK(std::sqrt(YardsSq(kParks[w], kSpots[j])) > Tune::kMixedYd + Tune::kParkYd);
        }
        // The coal reaches any guard in its 15 s at a run (7 yd/s), with room to spare.
        for (Spot const& spot : kSpots)
            CHECK(std::sqrt(YardsSq(spot, kCoals)) / 7.f * 1000.f < float(Tune::kCarryMs) / 2.f);
        for (std::uint32_t n = 1; n <= 4; ++n)
            for (std::uint32_t i = 0; i < n; ++i)
                CHECK(std::sqrt(YardsSq(LandingSpot(i, n), kCoals)) < Tune::kCoalsYd);
    }

    void TestShields()
    {
        std::array<GuardView, kGuards> guards = AtTheirSpots();
        std::array<std::uint8_t, kGuards> worn = ShieldsOf(guards, WING_NORTH);
        for (std::size_t i = 0; i < kGuards; ++i)
            CHECK(worn[i] == (WingAt(i) == WING_NORTH ? WEARS_WHITE : WEARS_PURPLE));
        worn = ShieldsOf(guards, WING_SOUTH);
        for (std::size_t i = 0; i < kGuards; ++i)
            CHECK(worn[i] == (WingAt(i) == WING_SOUTH ? WEARS_WHITE : WEARS_PURPLE));

        // The south Elite in the north wing: it and whom it touches wear both.
        std::size_t const elite = IndexOf(WING_SOUTH, KIND_ELITE);
        std::size_t const north = IndexOf(WING_NORTH, KIND_ELITE);
        guards[elite].at = kSpots[north];
        worn = ShieldsOf(guards, WING_NORTH);
        CHECK(worn[elite] == (WEARS_WHITE | WEARS_PURPLE));
        CHECK(worn[north] == (WEARS_WHITE | WEARS_PURPLE));
        // On its way it mixes with nobody and keeps its own color.
        guards[elite].away = true;
        worn = ShieldsOf(guards, WING_NORTH);
        CHECK(worn[elite] == WEARS_PURPLE && worn[north] == WEARS_WHITE);
        // Burned: no shield, and it gives none.
        guards[elite].away = false;
        guards[elite].burned = true;
        worn = ShieldsOf(guards, WING_NORTH);
        CHECK(worn[elite] == WEARS_NONE && worn[north] == WEARS_WHITE);
        // The dead wear none, nor does the last one alive.
        guards = AtTheirSpots();
        for (std::size_t i = 1; i < kGuards; ++i)
            guards[i].alive = false;
        worn = ShieldsOf(guards, WING_NORTH);
        for (std::uint8_t const w : worn)
            CHECK(w == WEARS_NONE);
        guards[1].alive = true;
        worn = ShieldsOf(guards, WING_NORTH);
        CHECK(worn[0] == WEARS_WHITE && worn[1] == WEARS_WHITE && worn[2] == WEARS_NONE);
    }

    void TestReturns()
    {
        CHECK(ReturnPct(WEARS_WHITE, true, false) == 50);
        CHECK(ReturnPct(WEARS_WHITE, false, false) == 0);
        CHECK(ReturnPct(WEARS_PURPLE, true, false) == 0);
        CHECK(ReturnPct(WEARS_PURPLE, false, false) == 50);
        CHECK(ReturnPct(WEARS_WHITE | WEARS_PURPLE, true, false) == 50);
        CHECK(ReturnPct(WEARS_WHITE | WEARS_PURPLE, false, false) == 50);
        CHECK(ReturnPct(WEARS_WARD, true, false) == 100 && ReturnPct(WEARS_WARD, false, false) == 100);
        CHECK(ReturnPct(WEARS_WHITE | WEARS_WARD, false, false) == 100);
        CHECK(ReturnPct(WEARS_NONE, true, false) == 0 && ReturnPct(WEARS_NONE, false, false) == 0);
        // Its current target is never burned.
        CHECK(ReturnPct(WEARS_WHITE | WEARS_PURPLE | WEARS_WARD, true, true) == 0);
        CHECK(ReturnedOf(4000, 50) == 2000 && ReturnedOf(4000, 100) == 4000 && ReturnedOf(1, 50) == 0);
        CHECK(ReturnedOf(3000000000u, 100) == 3000000000u);
    }

    void TestInheritance()
    {
        McMajordomo::Living const all = Without({});
        for (AbilityRow const& row : kAbilities)
        {
            bool const casts = row.duty != Duty::Heroic;
            CHECK(CasterPool(row.kind, row.duty, false, all).size() == (casts ? 2u : 0u));
            CHECK(CasterPool(row.kind, row.duty, true, all).size() == 2);
            // One twin down: the other alone.
            McMajordomo::Living const one = Without({ IndexOf(WING_NORTH, row.kind) });
            CHECK(CasterPool(row.kind, row.duty, true, one) == std::vector<std::size_t>{
                IndexOf(WING_SOUTH, row.kind) });
            // Both down: heroic passes it to all six, normal ends it; a baseline dies with its kind.
            McMajordomo::Living const none = Without({ IndexOf(WING_NORTH, row.kind), IndexOf(WING_SOUTH,
                row.kind) });
            CHECK(CasterPool(row.kind, row.duty, false, none).empty());
            CHECK(CasterPool(row.kind, row.duty, true, none).size() == (row.duty == Duty::Baseline ? 0u : 6u));
        }

        // The Champion, of every kind: normal gives it the signatures only, heroic all eight.
        for (std::size_t last = 0; last < kGuards; ++last)
        {
            McMajordomo::Living alive{};
            alive[last] = true;
            CHECK(CountLiving(alive) == 1);
            std::uint32_t normal = 0;
            std::uint32_t heroic = 0;
            for (AbilityRow const& row : kAbilities)
            {
                if (row.duty == Duty::Baseline)
                    continue;
                normal += !CasterPool(row.kind, row.duty, false, alive).empty();
                heroic += !CasterPool(row.kind, row.duty, true, alive).empty();
            }
            CHECK(normal == (KindAt(last) == KIND_HEALER ? 4u : 3u));     // a Healer keeps its own Renew
            CHECK(heroic == 8);
            CHECK(CasterPool(KIND_HEALER, Duty::Signature, false, alive).size() == 1);     // it Wards itself
        }
        // Two left on normal: nothing passes yet.
        CHECK(CasterPool(KIND_WEAVER, Duty::Signature, false, Without({ 1, 2, 3, 5, 6, 7 })).empty());
    }

    void TestTurns()
    {
        auto const any = [](std::size_t) { return true; };
        std::vector<std::size_t> const twins{ 1, 5 };
        CHECK(TakeTurn(twins, kGuards - 1, any) == 1u);
        CHECK(TakeTurn(twins, 1, any) == 5u);
        CHECK(TakeTurn(twins, 5, any) == 1u);
        CHECK(TakeTurn(twins, 1, [](std::size_t i) { return i != 5; }) == 1u);      // its twin is busy
        CHECK(!TakeTurn(twins, 1, [](std::size_t) { return false; }));
        CHECK(!TakeTurn({}, 0, any));
        // The heirs go round.
        std::vector<std::size_t> const heirs{ 0, 2, 3, 4, 6, 7 };
        std::size_t last = kGuards - 1;
        std::vector<std::size_t> order;
        for (std::size_t n = 0; n < heirs.size(); ++n)
        {
            last = *TakeTurn(heirs, last, any);
            order.push_back(last);
        }
        CHECK(order == heirs);

        CHECK(NextDue(5000, 15000, 5000) == 20000);
        CHECK(NextDue(5000, 15000, 7000) == 20000);         // a late one stays on its grid
        CHECK(NextDue(5000, 15000, 4000) == 5000);
        CHECK(NextDue(5000, 15000, 21000) == 35000);
    }

    // The design's first 30 s, and no wait longer than its own period.
    void TestTimers()
    {
        auto const row = [](Ability a) { return kAbilities[a]; };
        CHECK(row(AB_FLAME_STRIKE).firstMs == 5000 && row(AB_FLAME_STRIKE).everyMs == 15000);
        CHECK(row(AB_CHARGE).firstMs == 8000 && row(AB_CHARGE).everyMs == 20000);
        CHECK(row(AB_RENEW).firstMs == 10000 && row(AB_RENEW).everyMs == 15000);
        CHECK(row(AB_STEP).firstMs == 12000 && row(AB_STEP).everyMs == 20000);
        CHECK(row(AB_IGNITE).firstMs == 20000 && row(AB_IGNITE).everyMs == 30000);
        CHECK(row(AB_SHADOW_CRASH).firstMs == 2000 && row(AB_SHADOW_CRASH).everyMs == 20000);
        CHECK(row(AB_WHIRLWIND).firstMs == 18000 && row(AB_WHIRLWIND).everyMs == 20000);
        CHECK(row(AB_HOLY_NOVA).firstMs == 3000 && row(AB_HOLY_NOVA).everyMs == 20000);
        CHECK(row(AB_FIREBALL).everyMs == 3000);
        std::set<std::string> keys;
        for (AbilityRow const& r : kAbilities)
        {
            CHECK(r.retryMs < r.everyMs);
            keys.insert(r.key);
        }
        CHECK(keys.size() == AB_COUNT);
        // The Volley lands at 0:15, a Nova never with a Whirlwind.
        CHECK(row(AB_STEP).firstMs + Tune::kVolleyCastMs == 15000);
        for (std::uint32_t nova = row(AB_HOLY_NOVA).firstMs; nova < 600000; nova += row(AB_HOLY_NOVA).everyMs)
            for (std::uint32_t whirl = row(AB_WHIRLWIND).firstMs; whirl < 600000; whirl += row(AB_WHIRLWIND).everyMs)
                CHECK(nova + Tune::kNovaWarnMs <= whirl || whirl + Tune::kWhirlWarnMs + Tune::kWhirlMs <= nova + 1000);
    }

    void TestTradesAndThrows()
    {
        CHECK(TradeAfter(0) == 30000 && TradeAfter(29999) == 30000 && TradeAfter(30000) == 60000);
        CHECK(TradeAfter(330000) == 360000);
        CHECK(TradeAfter(360000) == 370000 && TradeAfter(361000) == 370000 && TradeAfter(370000) == 380000);
        CHECK(ThrowAfter(0) == 15000 && ThrowAfter(15000) == 45000 && ThrowAfter(16000) == 45000);
        for (std::uint32_t trade = TradeAfter(0); trade < Tune::kTradeFastFromMs; trade = TradeAfter(trade))
            for (std::uint32_t t = ThrowAfter(0); t < Tune::kTradeFastFromMs; t = ThrowAfter(t))
                CHECK(trade != t);
    }

    struct Beats
    {
        std::uint32_t fired = 0;
        std::uint32_t late = 0;
        std::uint32_t forced = 0;
        std::uint32_t maxWait = 0;
        std::uint32_t inside = 0;       // forced or not, fired in the 3 s before a trade or a throw
    };

    void TestCoalPickup()
    {
        // Thrown, and the server still has them where they stood: no coal, however many looks fall before the answer.
        bool seen = false;
        CHECK(CoalPickup(seen, false, 0) == CoalStep::Wait && !seen);
        CHECK(CoalPickup(seen, false, 250) == CoalStep::Wait && !seen);
        // They land, then leave.
        CHECK(CoalPickup(seen, true, 400) == CoalStep::Wait && seen);
        CHECK(CoalPickup(seen, true, 3000) == CoalStep::Wait);
        CHECK(CoalPickup(seen, false, 3250) == CoalStep::Take);
        // Long on the coals, then off them: still theirs.
        CHECK(CoalPickup(seen, false, Tune::kCoalArriveMs * 3) == CoalStep::Take);
        // The answer never came: no coal, and they are not held out of the picks for the rest of the fight.
        seen = false;
        CHECK(CoalPickup(seen, false, Tune::kCoalArriveMs - 1) == CoalStep::Wait);
        CHECK(CoalPickup(seen, false, Tune::kCoalArriveMs) == CoalStep::Lost && !seen);
        CHECK(Tune::kCoalArriveMs < Tune::kThrowEveryMs);
    }

    // The carried brands against the trades and throws, ten minutes, with every possible number of them held.
    void TestBrandBeats()
    {
        for (std::uint32_t const held : { 0x01u, 0x7Fu })
            for (bool const trades : { true, false })
            {
                MoltenCoreKit::BrandSchedule beats;
                beats.Start({}, 0, held, BRAND_NONE);
                Beats out;
                for (std::uint32_t t = kTick; t <= 600000; t += kTick)
                    for (MoltenCoreKit::BrandSchedule::Fired const& f : beats.Update(kTick,
                        [t, trades](std::uint32_t) { return BrandBusyAt(t, trades); },
                        [](std::uint32_t) { return false; }))
                    {
                        ++out.fired;
                        out.maxWait = std::max(out.maxWait, f.atMs - f.dueMs);
                        out.late += f.atMs > f.dueMs;
                        out.inside += BrandBusyAt(t, trades);
                    }
                std::printf("majordomo beats, held %02x trades %d: %u fired, %u waited, longest %u ms, %u in a busy "
                    "window\n", held, trades ? 1 : 0, out.fired, out.late, out.maxWait, out.inside);
                CHECK(out.fired >= 18);
                CHECK(out.inside == 0);
                CHECK(out.maxWait <= MoltenCoreKit::BrandScheduleSpec{}.maxWaitMs);
            }
        CHECK(BrandBusyAt(27000) && BrandBusyAt(29999) && !BrandBusyAt(30000) && !BrandBusyAt(26999));
        CHECK(BrandBusyAt(12000) && BrandBusyAt(14999) && !BrandBusyAt(15000));
        CHECK(!BrandBusyAt(27000, false) && BrandBusyAt(12000, false));
    }

    void TestPercents()
    {
        CHECK(Near(GuardPct(30.f, 0, false), 30.f));
        CHECK(Near(GuardPct(30.f, 7, false), 46.8f));       // the design's Champion: Volley 47%
        CHECK(Near(GuardPct(40.f, 7, false), 62.4f));       // Flame Strike 62%
        CHECK(Near(GuardPct(50.f, 7, false), 78.f));        // Shadow Crash 78%
        CHECK(Near(GuardPct(2.f, 7, false) * 10.f, 31.2f)); // Ignite 31%
        CHECK(Near(GuardPct(30.f, 9, false), 46.8f));       // never more than seven
        CHECK(Near(GuardPct(20.f, 0, true), 25.f));
        CHECK(Tune::kInspirePct == 25);
        CHECK(Tune::kRenewTickPct * float(Tune::kRenewMs / Tune::kRenewTickMs) == 4.f);
        // Heroic is never below normal.
        CHECK(GuardHealthPerPlayer(true) > GuardHealthPerPlayer(false));
    }

    void TestCoalCalls()
    {
        CHECK(!CallGuard({}));
        std::vector<CoalTarget> guards;
        for (std::size_t i = 0; i < kGuards; ++i)
            guards.push_back({ i, kKinds[KindAt(i)].killRank, false, false, false });
        std::size_t const healer = IndexOf(WING_NORTH, KIND_HEALER);
        std::size_t const twin = IndexOf(WING_SOUTH, KIND_HEALER);
        CHECK(CallGuard(guards) == healer);
        guards[healer].taken = true;        // two coals on one guard waste one
        CHECK(CallGuard(guards) == twin);
        guards[healer].taken = false;
        guards[healer].burned = true;
        CHECK(CallGuard(guards) == twin);
        guards[IndexOf(WING_SOUTH, KIND_ELITE)].warded = true;
        CHECK(CallGuard(guards) == IndexOf(WING_SOUTH, KIND_ELITE));
        // Only one left, burned already: it is still refreshed.
        CHECK(CallGuard({ { 3, 6, false, true, true } }) == 3u);
    }

    // HANDOFF 3.6: 6.0M at 20 players, about 5:20 with the Champion's heal; the same clock at 40.
    void TestPace()
    {
        struct Row
        {
            char const* name;
            double perSecond;       // at 20 players
        };
        for (bool const heroic : { false, true })
            for (std::uint32_t const raid : { 20u, 40u })
            {
                double const all = double(GuardHealthPerPlayer(heroic)) * kGuards * raid;
                double const withChampion = all + double(GuardHealthPerPlayer(heroic)) * raid;
                for (Row const& row : { Row{ "design", heroic ? 31000. : 24800. }, Row{ "bots still", 28000. },
                    Row{ "bots moving", 20500. }, Row{ "bots heavy", 12500. } })
                    std::printf("majordomo %s at %u, %-11s %6.0f/s: %4.2fM %4.0f s, with the Champion's heal %4.0f "
                        "s\n", heroic ? "heroic" : "normal", raid, row.name, row.perSecond * raid / 20., all / 1.e6,
                        all / (row.perSecond * raid / 20.), withChampion / (row.perSecond * raid / 20.));
                CHECK(Near(float(all / (raid * (heroic ? 400000. : 300000.))), 1.f));
            }
    }

    void TestPeak()
    {
        std::printf("majordomo peak at 40: normal %u, heroic %u, with the brands' 19 %u (cap 256)\n",
            PeakMechanics(40, false), PeakMechanics(40, true), PeakMechanics(40, true) + 19);
        CHECK(PeakMechanics(40, true) + 19 < 128);
        CHECK(PeakMechanics(20, false) < PeakMechanics(20, true));
    }

    std::string Source(char const* name)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src/MoltenCore" / name);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    void TestCache()
    {
        // 1 item per 5 players as the frame counted them; a slot set by hand counts who is there.
        CHECK(CacheItems(4, 0) == 4 && CacheItems(4, 40) == 4 && CacheItems(8, 40) == 8);
        CHECK(CacheItems(0, 0) == 1 && CacheItems(0, 4) == 1 && CacheItems(0, 20) == 4 && CacheItems(0, 40) == 8);
        CHECK(CacheItems(1000, 0) == kCacheItemsMax);
        // Beside the ten items of his list the chest's own table gives four rows at most: Fiery Core, Narain's, a
        // recipe, the Eye or the Leaf. The engine holds 18.
        CHECK(DungeonKit::kLootRowCap >= 10 + 4);

        // The save: owed items through a reload, with every slot and extra of the instance's own string untouched.
        McSave save;
        save.states[SLOT_MAJORDOMO] = DungeonKit::State::Done;
        save.states[SLOT_LUCIFRON] = DungeonKit::State::Done;
        save.brandLast = 3;
        save.hardModeKill = 0;
        for (std::uint32_t owed : { 0u, 1u, 4u, 8u, 16u, kCacheItemsMax })
        {
            std::string const text = FormatMcSave(save) + FormatCacheSave(owed);
            CHECK(ReadCacheSave(text) == owed);
            McSave back;
            CHECK(ParseMcSave(text, back) && back.states == save.states && back.brandLast == 3);
            CHECK(FormatMcSave(back) == FormatMcSave(save));
        }
        // Saves without it owe nothing: the stock script's, this build's older ones, a damaged tail.
        CHECK(ReadCacheSave("M C 3 3 3 3 3 3 3 3 3 0 ") == 0 && ReadCacheSave("") == 0);
        CHECK(ReadCacheSave(FormatMcSave(save)) == 0);
        CHECK(ReadCacheSave(FormatMcSave(save) + " L") == 0 && ReadCacheSave(FormatMcSave(save) + " L x") == 0);
        CHECK(ReadCacheSave(FormatMcSave(save) + " L 41") == 0 && ReadCacheSave(" L 99999999999999999999") == 0);

        // His lists, and what only the engine can prove, pinned in the source: the count is handed over at the kill
        // hook (the frame drops it before the slot is DONE), and one open settles the debt.
        CHECK(BossListRef(kSlot, false) == 1702018 && BossListRef(kSlot, true) == 1702028);
        std::string const boss = Source("boss_majordomo_rework.cpp");
        std::size_t const kill = boss.find("void OnKill(Unit*");
        CHECK(kill != std::string::npos && boss.find("SetData(DATA_CACHE_LOOT, LootCount())", kill) < boss.find("void "
            "OnWon()", kill));
        std::string const place = Source("instance_molten_core_rework.cpp");
        std::size_t const draw = place.find("DrawInto(*loot");
        CHECK(draw != std::string::npos && place.find("SetData(DATA_CACHE_LOOT, 0)", draw) != std::string::npos);
        CHECK(place.find("new mcore_cache_loot();") != std::string::npos);
    }

    void TestScene()
    {
        // Stock's clock from the last guard to the teleport, and from the word to the fire.
        CHECK(SceneTime::kDefeat2 + SceneTime::kDefeat3 + SceneTime::kTeleport == 37000);
        CHECK(SceneTime::kEmerge < SceneTime::kRagnaros1);
        CHECK(ArenaFor(SLOT_RAGNAROS).Contains({ kSummonWalk.x, kSummonWalk.y }, kSummonWalk.z));
    }
}

int main()
{
    TestSlot();
    TestIds();
    TestIndex();
    TestRoom();
    TestShields();
    TestReturns();
    TestInheritance();
    TestTurns();
    TestTimers();
    TestTradesAndThrows();
    TestBrandBeats();
    TestPercents();
    TestCoalCalls();
    TestCoalPickup();
    TestPace();
    TestPeak();
    TestCache();
    TestScene();
    return Report("mcore_majordomo_test");
}
