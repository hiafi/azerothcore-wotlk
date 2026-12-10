// Host tests for RazorfenKraulHardModeItemsLogic.h (the Razorfen Kraul gear stage, RKG-HM): the ids sit in the
// `razorfen_kraul_items` reservation's hard mode slice and clear the list slice, the item spell copy pools and the
// build's `razorfen_kraul` block; IsItemSpell / BaseOf / TierIdsOf; the once-per-cast stamp; the payout rule; the
// Jawbone's filters before its one roll (a refused target never spends it); the well's area check and its sight
// gate; the one-well rule; Swollen without a stack; the burn's landing (never off the map instance, never on a dead
// wearer) and its tick.
#include "../src/RazorfenKraul/RazorfenKraulHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace RazorfenKraulHardModeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsRazorfenKraulItems.first == 218660u && kSpellsRazorfenKraulItems.last == 218759u);
        CHECK(kSpellsHardMode.first == 218690u && kSpellsHardMode.last == 218719u);
        CHECK(kCreaturesRazorfenKraulItems.first == 301365u && kCreaturesRazorfenKraulItems.last == 301369u);
        CHECK(kDeclaredSpells.first == 218690u && kDeclaredSpells.last == 218695u);

        std::uint32_t expected = kSpellsHardMode.first;
        for (std::uint32_t id : { SPELL_JAWBONE_OF_THE_RISEN_CRONE, SPELL_TAINTED_WELL, SPELL_BULWARK_OF_THE_BOAR_GOD,
                 SPELL_SWOLLEN, SPELL_VIAL_OF_TAINTED_BLOOD, SPELL_TAINTED_BLOOD })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardMode.Contains(id));
            CHECK(kSpellsRazorfenKraulItems.Contains(id));
            CHECK(!(id >= 218660u && id <= 218689u));       // FX's list effects
            CHECK(!(id >= 218720u && id <= 218759u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
            CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
            CHECK(id < 220400u);                            // the dungeon build's `razorfen_kraul` spells start there
            CHECK(!(id >= 218560u && id <= 218659u));       // the Wailing Caverns gear
            CHECK(IsDeclared(id));
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);                        // a base spell stands for itself
        }
        CHECK(expected == 218696u);
        CHECK(!IsItemSpell(218660u));                       // a declared list effect is not a hard mode item spell
        // not ours: stock spells (never an id inside a reservation or a copy pool: a spare may be declared later and
        // the write run mints in the pools)
        CHECK(!IsDeclared(845u) && !IsItemSpell(845u) && BaseOf(845u) == 845u);
        CHECK(!IsDeclared(42842u) && !IsItemSpell(42842u));
    }

    void TestTierIds()
    {
        std::uint32_t ids[kMaxTiers] = {};
        std::size_t const count = TierIdsOf(SPELL_TAINTED_WELL, ids, kMaxTiers);
        CHECK(count >= 1 && count <= kMaxTiers);            // the base, plus the copies the write run minted
        CHECK(ids[0] == SPELL_TAINTED_WELL);
        for (std::size_t i = 1; i < count; ++i)
        {
            CHECK(BaseOf(ids[i]) == SPELL_TAINTED_WELL);
            CHECK(IsItemSpell(ids[i]));
            CHECK(!IsDeclared(ids[i]));
        }
        std::uint32_t one[1] = {};
        CHECK(TierIdsOf(SPELL_JAWBONE_OF_THE_RISEN_CRONE, one, 1) == 1 && one[0] == SPELL_JAWBONE_OF_THE_RISEN_CRONE);
        // percents only: one spell for every tier, no copies
        for (std::uint32_t id : { SPELL_BULWARK_OF_THE_BOAR_GOD, SPELL_SWOLLEN, SPELL_VIAL_OF_TAINTED_BLOOD,
                 SPELL_TAINTED_BLOOD })
            CHECK(TierIdsOf(id, ids, kMaxTiers) == 1);
    }

    void TestOneRollPerCast()
    {
        int spellA = 0;
        int spellB = 0;
        CastStamp rolled;
        CastStamp const first{ &spellA, 42842u, 3, CastMoment(0, 1000) };
        CHECK(!SameCast(rolled, first));                    // nothing rolled yet
        rolled = first;
        CHECK(SameCast(rolled, first));                     // the same cast's second target: no roll
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 42842u, 4, CastMoment(0, 1000) }));  // the next cast count
        CHECK(!SameCast(rolled, CastStamp{ &spellB, 42842u, 3, CastMoment(0, 1000) }));  // another Spell object
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 42843u, 3, CastMoment(0, 1000) }));  // another spell id
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 42842u, 3, CastMoment(0, 1050) }));  // a later update
        CHECK(!SameCast(rolled, CastStamp{}));              // no spell: always its own attempt
        CHECK(!SameCast(CastStamp{}, CastStamp{}));
        // a traveling spell keeps its launch moment for every target it reaches later
        CHECK(CastMoment(800, 1000) == 800u && CastMoment(0, 1000) == 1000u);
        rolled = CastStamp{ &spellA, 116u, 1, CastMoment(800, 1000) };
        CHECK(SameCast(rolled, CastStamp{ &spellA, 116u, 1, CastMoment(800, 1400) }));
        // TakeRoll records the stamp: the first target rolls, the same cast's next target does not
        CastStamp taken;
        CHECK(TakeRoll(taken, first));
        CHECK(!TakeRoll(taken, first));
        CHECK(TakeRoll(taken, CastStamp{ &spellA, 42842u, 4, CastMoment(0, 1000) }));   // the next cast rolls
        CHECK(TakeRoll(taken, CastStamp{}) && TakeRoll(taken, CastStamp{}));             // no spell: every one rolls
    }

    PayoutTarget Enemy()
    {
        PayoutTarget t;
        t.alive = true;
        t.attackable = true;
        t.inCombat = true;
        return t;
    }

    void TestPayoutTarget()
    {
        CHECK(PayoutReaches(Enemy()));
        PayoutTarget t = Enemy();
        t.alive = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.attackable = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.inCombat = false;
        CHECK(!PayoutReaches(t));                           // a bonus never pulls
        t = Enemy();
        t.breakableCrowdControl = true;
        CHECK(!PayoutReaches(t));                           // never breaks a sheep
        t = Enemy();
        t.playerSide = true;
        CHECK(!PayoutReaches(t));                           // PvE only
        CHECK(!PayoutReaches(PayoutTarget{}));
    }

    void TestJawboneRollsOnce()
    {
        // RKG-R m2: the filters run before the cast's one roll (the Flask's order). A Blizzard whose first target is
        // sheeped, then reaches an enemy in combat: the refused target spends nothing, the valid one rolls, and a
        // third target of the same cast rolls nothing.
        int blizzard = 0;
        CastStamp rolled;
        CastStamp const cast{ &blizzard, 42940u, 2, CastMoment(0, 5000) };
        PayoutTarget sheeped = Enemy();
        sheeped.breakableCrowdControl = true;
        CHECK(!JawboneRolls(rolled, cast, 5000, 0, sheeped));
        CHECK(!SameCast(rolled, cast));                     // the refused target left the stamp alone
        CHECK(JawboneRolls(rolled, cast, 5000, 0, Enemy()));
        CHECK(SameCast(rolled, cast));                      // the valid target spent the roll
        CHECK(!JawboneRolls(rolled, cast, 5000, 0, Enemy()));
        PayoutTarget calm = Enemy();
        calm.inCombat = false;
        CHECK(!JawboneRolls(rolled, CastStamp{ &blizzard, 42940u, 3, CastMoment(0, 6000) }, 6000, 0, calm));

        // a hit while the wearer's well is open spends nothing either: once it closes, the same cast's next target
        // that passes still rolls
        CastStamp open;
        CastStamp const during{ &blizzard, 42940u, 4, CastMoment(0, 7000) };
        CHECK(!JawboneRolls(open, during, 7000, 9000, Enemy()));
        CHECK(!SameCast(open, during));
        CHECK(JawboneRolls(open, during, 9000, 9000, Enemy()));
    }

    void TestWellFilter()
    {
        CHECK(WellHolds(Enemy(), true));
        CHECK(!WellHolds(Enemy(), false));                  // behind a wall from the well
        PayoutTarget t = Enemy();
        t.inCombat = false;
        CHECK(!WellHolds(t, true));                         // a pack beside the fight is never pulled
        t = Enemy();
        t.breakableCrowdControl = true;
        CHECK(!WellHolds(t, true));                         // a sheep walking into the well is left alone
        t = Enemy();
        t.playerSide = true;
        CHECK(!WellHolds(t, true));
        t = Enemy();
        t.alive = false;
        CHECK(!WellHolds(t, true));
        t = Enemy();
        t.attackable = false;
        CHECK(!WellHolds(t, true));
        // mutation: a check that ignored the sight would let this one through
        CHECK(WellHolds(Enemy(), true) != WellHolds(Enemy(), false));
    }

    void TestOneWell()
    {
        // the one-well rule: no well while the last one is open
        std::uint64_t ends = 0;
        CHECK(MayOpenWell(1000, ends));                     // no well yet
        ends = WellEndsAt(1000, 8000);
        CHECK(ends == 9000u);
        CHECK(!MayOpenWell(1000, ends));
        CHECK(!MayOpenWell(8999, ends));                    // still open
        CHECK(MayOpenWell(9000, ends));                     // it closed
        CHECK(MayOpenWell(20000, ends));
        // the 10 sec internal cooldown already outlasts the 8 sec well: the earliest next proc finds it closed
        CHECK(MayOpenWell(1000 + 10000, WellEndsAt(1000, 8000)));
        // a well spell with no duration falls back to the doc's 8 sec
        CHECK(WellEndsAt(500, 0) == 8500u && kWellFallbackMs == 8000);
        CHECK(WellEndsAt(500, -1) == 8500u);
        CHECK(WellEndsAt(0, 12000) == 12000u);              // a retuned well keeps its own length
    }

    void TestSwollen()
    {
        // no stack: each proc keeps one stack and refreshes the 10 sec
        std::uint8_t stacks = 0;
        stacks = SwollenStacksAfterProc(stacks, 0);
        CHECK(stacks == 1);
        stacks = SwollenStacksAfterProc(stacks, 0);
        CHECK(stacks == 1);                                 // a second proc does not stack (Charlga's does)
        stacks = SwollenStacksAfterProc(stacks, 0);
        CHECK(stacks == 1);
        // mutation: a stacking aura (cap 3) would climb, so the cap 0 reading matters
        CHECK(SwollenStacksAfterProc(1, 3) == 2);
        CHECK(SwollenStacksAfterProc(3, 3) == 3);
        // the percent: 5% on every tier (G9 A), never more however often the shield blocks
        CHECK(SwollenDamagePct(0, 5) == 0);
        CHECK(SwollenDamagePct(1, 5) == 5);
        CHECK(SwollenDamagePct(SwollenStacksAfterProc(SwollenStacksAfterProc(0, 0), 0), 5) == 5);
    }

    void TestBurn()
    {
        BurnStart const start{ 47, 11 };
        BurnLanding now;
        now.wearerInWorld = true;
        now.wearerAlive = true;
        now.wearerMapId = 47;
        now.wearerInstanceId = 11;
        CHECK(BurnLands(start, now));
        now.wearerAlive = false;
        CHECK(!BurnLands(start, now));                      // died in the same update: nothing to burn
        now.wearerAlive = true;
        now.wearerInWorld = false;
        CHECK(!BurnLands(start, now));                      // logged out or between maps
        now.wearerInWorld = true;
        now.wearerMapId = 1;
        CHECK(!BurnLands(start, now));                      // hearthed out
        now.wearerMapId = 47;
        now.wearerInstanceId = 12;
        CHECK(!BurnLands(start, now));                      // another copy of the dungeon
        now.wearerInstanceId = 11;
        CHECK(BurnLands(start, now));

        // a tick: 2% of maximum health, rounded up as the engine does
        CHECK(BurnTickDamage(7000, 2) == 140u);
        CHECK(BurnTickDamage(7001, 2) == 141u);             // 140.02 rounds up
        CHECK(BurnTickDamage(1, 2) == 1u);                  // never 0 on a living wearer
        CHECK(BurnTickDamage(0, 2) == 0u);
        CHECK(BurnTickDamage(4000000000u, 2) == 80000000u); // no overflow on a huge pool
        // 20 sec at 2 sec: 10 ticks, 20% of maximum health with no haste
        CHECK(BurnTicks(20000, 2000) == 10);
        CHECK(BurnTicks(20000, 2000) * 2 == 20);
        CHECK(BurnTicks(20000, 0) == 0 && BurnTicks(0, 2000) == 0);
        // it can kill a wearer nobody heals (G12 A): ten 10% ticks sum to the whole pool or more
        std::uint32_t total = 0;
        for (int i = 0; i < 10; ++i)
            total += BurnTickDamage(9999, 10);
        CHECK(total >= 9999u);
    }
}

int main()
{
    TestIds();
    TestTierIds();
    TestOneRollPerCast();
    TestPayoutTarget();
    TestJawboneRollsOnce();
    TestWellFilter();
    TestOneWell();
    TestSwollen();
    TestBurn();
    return Report("razorfen_kraul_hard_mode_items_test");
}
