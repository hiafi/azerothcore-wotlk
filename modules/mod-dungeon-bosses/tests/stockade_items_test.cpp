// Host tests for StockadeItemsLogic.h (the Stormwind Stockade gear stage): the ids sit in the
// `stormwind_stockade_items` reservation and clear the item spell copy ranges, the build's reservation start and the
// neighbors; the base and tier lookups; one roll per cast; the payout filter (in combat, no breakable crowd control);
// the Token's heal threshold (health before the heal); one fuse or mark per target and when each ends in a blast or a
// strike; the boss rule; the guards' target picker and hold; the Lantern's Night Blind gate.
#include "../src/Stockade/StockadeItemsLogic.h"
#include "ItemSpellCopies.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>
#include <vector>

using namespace StockadeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsStockadeItems.first == 216500u);
        CHECK(kSpellsStockadeItems.last == 216539u);
        CHECK(kSpellsListEffects.first == 216500u && kSpellsListEffects.last == 216519u);
        CHECK(kSpellsHardModeEffects.first == 216520u && kSpellsHardModeEffects.last == 216539u);
        CHECK(kSpellsStockadeItems.last < 216540u);                 // the build's `stormwind_stockade` starts there
        CHECK(kCreaturesStockadeItems.first == 301350u && kCreaturesStockadeItems.last == 301354u);
        CHECK(kCreaturesStockadeItems.last < 301520u);              // the build's creatures start there

        std::uint32_t expected = kSpellsListDeclared.first;
        for (std::uint32_t id : { SPELL_REPRIEVE_TOKEN, SPELL_REPRIEVE, SPELL_MORBENTS_DRAUGHT, SPELL_THANDOL_CHARGE,
                 SPELL_THANDOL_FUSE, SPELL_THANDOL_BLAST, SPELL_SMOKE_BOMB, SPELL_SMOKE_BOMB_ZONE, SPELL_PRISON_SHANK,
                 SPELL_PRISON_SHANK_BLEED })
        {
            CHECK(id == expected);                                  // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsListEffects.Contains(id));
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);
        }
        CHECK(expected - 1 == kSpellsListDeclared.last);
        expected = kSpellsHardModeDeclared.first;
        for (std::uint32_t id : { SPELL_LANTERN, SPELL_LANTERN_LIGHT, SPELL_LANTERN_NIGHT_BLIND, SPELL_LANTERN_LOOK,
                 SPELL_WHISTLE, SPELL_WHISTLE_RIOT_TAUNT, SPELL_BLADE, SPELL_BLADE_MARK, SPELL_BLADE_STRIKE,
                 SPELL_WHISTLE_RIOT_STRIKE })
        {
            CHECK(id == expected);
            ++expected;
            CHECK(kSpellsHardModeEffects.Contains(id));
            CHECK(IsItemSpell(id));
        }
        CHECK(expected - 1 == kSpellsHardModeDeclared.last);
        CHECK(kCreaturesStockadeItems.Contains(NPC_WHISTLE_RIOT_GUARD));

        // the spare ids, the neighbors and the item spell copy blocks are not ours
        for (std::uint32_t id : { 216510u, 216519u, 216530u, 216539u })
            CHECK(!IsItemSpell(id));                                // spare
        CHECK(!IsItemSpell(216499u));                               // Zul'Gurub's last
        CHECK(!IsItemSpell(216540u));                               // the build's first
        CHECK(!IsItemSpell(214680u));                               // Uldaman's Waking Stone
    }

    void TestTierLookups()
    {
        // ItemSpellCopies::Resolve gives a base id its own id when the cast is a base spell (no copies minted yet
        // before the write run; after it each tier resolves inside its group). ForEachTierOf always visits the base.
        CHECK(ItemSpellCopies::Resolve(SPELL_THANDOL_CHARGE, SPELL_THANDOL_FUSE) == SPELL_THANDOL_FUSE);
        CHECK(ItemSpellCopies::Resolve(SPELL_BLADE, SPELL_BLADE_MARK) == SPELL_BLADE_MARK);
        std::vector<std::uint32_t> visited;
        ForEachTierOf(SPELL_THANDOL_FUSE, [&](std::uint32_t id) { visited.push_back(id); });
        CHECK(!visited.empty() && visited.front() == SPELL_THANDOL_FUSE);
        for (std::uint32_t id : visited)
            CHECK(BaseOf(id) == SPELL_THANDOL_FUSE);
        // every copy the table holds of a declared spell reads back to its base
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (kSpellsListDeclared.Contains(copy.base) || kSpellsHardModeDeclared.Contains(copy.base))
                CHECK(BaseOf(copy.copy) == copy.base && IsItemSpell(copy.copy));
            else
                CHECK(!IsItemSpell(copy.copy));
    }

    void TestOneRollPerCast()
    {
        int spellA = 0;
        int spellB = 0;
        CastStamp const first{ &spellA, 216500, 1, 1000 };
        CHECK(SameCast(first, first));                              // the same cast's second target
        CHECK(!SameCast(first, CastStamp{ &spellB, 216500, 1, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &spellA, 216500, 2, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &spellA, 216500, 1, 1001 }));  // a reused address, a later cast
        CHECK(!SameCast(first, CastStamp{}));                       // an auto attack or a tick: always a roll
        CHECK(CastMoment(0, 5000) == 5000u);
        CHECK(CastMoment(4200, 5000) == 4200u);                     // a traveling spell keeps its launch moment
    }

    void TestPayoutFilter()
    {
        PayoutTarget victim{ true, true, true, false };
        CHECK(PayoutReaches(victim));
        CHECK(!PayoutReaches(PayoutTarget{ false, true, true, false }));    // dead
        CHECK(!PayoutReaches(PayoutTarget{ true, false, true, false }));    // not attackable
        CHECK(!PayoutReaches(PayoutTarget{ true, true, false, false }));    // out of combat: a bonus never pulls
        CHECK(!PayoutReaches(PayoutTarget{ true, true, true, true }));      // a sheep or a Gouge: never broken
    }

    void TestReprieveThreshold()
    {
        // 1,000 health: 300 is 30%, so "below 30%" before the heal means 299 or less
        CHECK(WasBelowThreshold(800, 600, 1000, 30));               // 200 before
        CHECK(WasBelowThreshold(899, 600, 1000, 30));               // 299 before
        CHECK(!WasBelowThreshold(900, 600, 1000, 30));              // 300 before: not below
        CHECK(!WasBelowThreshold(1000, 100, 1000, 30));             // 900 before
        CHECK(!WasBelowThreshold(250, 0, 1000, 30));                // a full overheal restored nothing
        CHECK(WasBelowThreshold(600, 600, 1000, 30));               // healed from 0 (a resurrection-less save)
        CHECK(WasBelowThreshold(500, 900, 1000, 30));               // clamped: never below zero
        CHECK(!WasBelowThreshold(100, 50, 0, 30));                  // no maximum
        CHECK(!WasBelowThreshold(100, 50, 1000, 0));                // no threshold
        CHECK(WasBelowThreshold(4000000000u, 3000000000u, 4000000000u, 30));   // no overflow (1e9 of 4e9)
    }

    void TestFuseAndMark()
    {
        CHECK(FuseBlasts(MarkEnd::Expired));
        CHECK(FuseBlasts(MarkEnd::Died));                           // a dead target's fuse blasts at its spot
        CHECK(!FuseBlasts(MarkEnd::Other));                         // dispelled or evaded: put out
        CHECK(MarkStrikes(MarkEnd::Expired, true, true));
        CHECK(!MarkStrikes(MarkEnd::Died, true, true));             // nothing to strike
        CHECK(!MarkStrikes(MarkEnd::Other, true, true));
        CHECK(!MarkStrikes(MarkEnd::Expired, false, true));         // a dead wearer strikes nothing
        CHECK(!MarkStrikes(MarkEnd::Expired, true, false));         // nor one on another map
    }

    void TestBossRule()
    {
        CHECK(!IsBoss(BossSigns{}));                                // a player
        CHECK(!IsBoss(BossSigns{ true, false, false, false, false }));      // trash
        CHECK(IsBoss(BossSigns{ true, true, false, false, false }));        // world boss
        CHECK(IsBoss(BossSigns{ true, false, true, false, false }));        // instance_encounters boss
        CHECK(IsBoss(BossSigns{ true, false, false, true, false }));        // binds the instance
        CHECK(IsBoss(BossSigns{ true, false, false, false, true }));        // a BossAI script
        CHECK(!IsBoss(BossSigns{ false, true, true, true, true }));         // not a creature: never
    }

    void TestGuardPicker()
    {
        std::vector<GuardCandidate> const none;
        CHECK(!AnyHoldable(none));
        CHECK(PickHold(none, 0) == 0u);

        // 1 near but a boss or sheep (not holdable), 2 at 8 yd, 3 at 4 yd, 4 at 12 yd
        std::vector<GuardCandidate> pack{ { 1, 2.0f, false }, { 2, 8.0f, true }, { 3, 4.0f, true },
            { 4, 12.0f, true } };
        CHECK(AnyHoldable(pack));
        CHECK(PickHold(pack, 0) == 3u);                             // nearest the wearer first
        CHECK(PickHold(pack, 3) == 2u);                             // never the other guard's
        CHECK(!AnyHoldable(std::vector<GuardCandidate>{ { 1, 2.0f, false } }));    // G11 A: the Use is refused

        GuardHolds holds;
        AssignHolds(holds, pack);
        CHECK(holds.hold[0] == 3u && holds.hold[1] == 2u);          // two different enemies
        // the next tick: both keep theirs while holdable, even if a nearer one appears
        pack.push_back({ 5, 1.0f, true });
        AssignHolds(holds, pack);
        CHECK(holds.hold[0] == 3u && holds.hold[1] == 2u);
        // guard 0's enemy dies (gone from the list): it takes the nearest free one
        pack = { { 2, 8.0f, true }, { 4, 12.0f, true }, { 5, 1.0f, true } };
        AssignHolds(holds, pack);
        CHECK(holds.hold[0] == 5u && holds.hold[1] == 2u);
        // guard 1's enemy is sheeped: it lets go and takes the next
        pack = { { 2, 8.0f, false }, { 4, 12.0f, true }, { 5, 1.0f, true } };
        AssignHolds(holds, pack);
        CHECK(holds.hold[0] == 5u && holds.hold[1] == 4u);
        // one enemy left: one guard holds it, the other waits
        pack = { { 4, 12.0f, true } };
        AssignHolds(holds, pack);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 4u);      // the guard that held it keeps it
        CHECK(holds.hold[0] != holds.hold[1]);
        // nothing left: both wait
        AssignHolds(holds, none);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 0u);
        CHECK(kMaxGuards == 2u);

        // SG-R M1: a dead or missing guard holds nothing and never reserves an enemy
        bool const both[kMaxGuards] = { true, true };
        bool const onlyGuard1[kMaxGuards] = { false, true };
        bool const onlyGuard0[kMaxGuards] = { true, false };
        bool const neither[kMaxGuards] = { false, false };
        // guard 0 holds A (1), guard 1 holds B (2); guard 0 dies: it lets A go, guard 1 keeps B
        std::vector<GuardCandidate> ab{ { 1, 3.0f, true }, { 2, 6.0f, true } };
        holds = GuardHolds{};
        AssignHolds(holds, ab, both);
        CHECK(holds.hold[0] == 1u && holds.hold[1] == 2u);
        AssignHolds(holds, ab, onlyGuard1);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 2u);
        // then B dies: the living guard 1 takes A, the dead guard's old enemy
        std::vector<GuardCandidate> const onlyA{ { 1, 3.0f, true } };
        AssignHolds(holds, onlyA, onlyGuard1);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 1u);
        // with more enemies the dead slot never claims the nearest: the survivor takes it when its own enemy dies
        holds = GuardHolds{};
        std::vector<GuardCandidate> abc{ { 1, 3.0f, true }, { 2, 6.0f, true }, { 3, 9.0f, true } };
        AssignHolds(holds, abc, both);
        CHECK(holds.hold[0] == 1u && holds.hold[1] == 2u);
        AssignHolds(holds, abc, onlyGuard1);
        abc = { { 1, 3.0f, true }, { 3, 9.0f, true } };
        AssignHolds(holds, abc, onlyGuard1);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 1u);
        // both dead: nothing held
        AssignHolds(holds, abc, neither);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 0u);
        // one guard summoned (a failed summon, or a guard count of 1): it takes the nearest
        holds = GuardHolds{};
        AssignHolds(holds, abc, onlyGuard0);
        CHECK(holds.hold[0] == 1u && holds.hold[1] == 0u);
        holds = GuardHolds{};
        AssignHolds(holds, abc, onlyGuard1);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 1u);
        // a guard resummoned (inactive, then active again): it takes the nearest enemy the other guard does not hold
        holds = GuardHolds{};
        AssignHolds(holds, abc, onlyGuard1);
        CHECK(holds.hold[1] == 1u);
        AssignHolds(holds, abc, both);
        CHECK(holds.hold[0] == 3u && holds.hold[1] == 1u);
        // a stale hold in an inactive slot never blocks the active one (cleared first)
        holds.hold[0] = 3u;
        holds.hold[1] = 0u;
        AssignHolds(holds, abc, onlyGuard1);
        CHECK(holds.hold[0] == 0u && holds.hold[1] == 1u);

        // SG-R m2, m3, n4: what makes an enemy holdable
        HoldSigns trash;
        trash.creature = trash.alive = trash.inCombatWithWearer = trash.attackable = trash.threatList = true;
        CHECK(IsHoldable(trash));
        auto without = [&](bool HoldSigns::*sign, bool value)
        {
            HoldSigns changed = trash;
            changed.*sign = value;
            return IsHoldable(changed);
        };
        CHECK(!without(&HoldSigns::creature, false));               // a player: never
        CHECK(!without(&HoldSigns::alive, false));
        CHECK(!without(&HoldSigns::inCombatWithWearer, false));
        CHECK(!without(&HoldSigns::attackable, false));
        CHECK(!without(&HoldSigns::boss, true));
        CHECK(!without(&HoldSigns::breakableCrowdControl, true));
        CHECK(!without(&HoldSigns::playerControlled, true));         // m3: a duel or battleground pet
        CHECK(!without(&HoldSigns::immuneToNpc, true));              // m2: never fights the guard
        CHECK(!without(&HoldSigns::threatList, false));              // m2: a totem ignores the taunt
        CHECK(!without(&HoldSigns::tauntImmune, true));              // m2
        CHECK(!without(&HoldSigns::heldByAnotherWhistle, true));     // n4: two Whistles never share one enemy

        // G3 B: a blow every 2nd pulse (the apply's tick 0 never strikes), 7 in a 15 sec Whistle
        CHECK(!RiotStrikeThisTick(0) && !RiotStrikeThisTick(1) && RiotStrikeThisTick(2) && !RiotStrikeThisTick(3));
        int blows = 0;
        for (std::uint32_t tick = 1; tick <= 15; ++tick)
            blows += RiotStrikeThisTick(tick) ? 1 : 0;
        CHECK(blows == 7);
        // G3 C: health a share of the wearer's maximum, never 0, no overflow
        CHECK(GuardHealth(10000, 50) == 5000u);
        CHECK(GuardHealth(1, 50) == 1u);
        CHECK(GuardHealth(10000, 0) == 1u);
        CHECK(GuardHealth(4000000000u, 100) == 4000000000u);
        CHECK(kWhistleSearchRadius >= 30.0f);
    }

    void TestLanternGate()
    {
        CHECK(CanLight(false, false));                              // first light: lit (and gets Night Blind)
        CHECK(CanLight(true, true));                                // this lantern's own Night Blind: still lit
        CHECK(!CanLight(true, false));                              // another lantern's: not lit for 3 min
        LanternMemory memory;
        CHECK(!memory.Lit(42));
        memory.Remember(42);
        memory.Remember(42);
        CHECK(memory.Lit(42) && memory.lit.size() == 1u);
        CHECK(!memory.Lit(43));
        LanternMemory other;
        CHECK(!CanLight(true, other.Lit(42)));                      // a second lantern skips the first one's unit
    }
}

int main()
{
    TestIds();
    TestTierLookups();
    TestOneRollPerCast();
    TestPayoutFilter();
    TestReprieveThreshold();
    TestFuseAndMark();
    TestBossRule();
    TestGuardPicker();
    TestLanternGate();
    return Report("stockade_items_test");
}
