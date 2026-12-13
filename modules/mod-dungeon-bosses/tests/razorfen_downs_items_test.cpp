// Host tests for RazorfenDownsItemsLogic.h and RazorfenDownsItemsCommon.h (the Razorfen Downs gear stage, RFDG-FX):
// the ids sit in the `razorfen_downs_items` reservation's list slice and clear the hard mode slice, the item spell
// copy pools and the build's `razorfen_downs` block; the once-per-cast roll taken after the filters (a refused first
// target never spends it); the payout rule (in combat, no breakable crowd control, never a player-side unit) and the
// area enemy rule with the sight from the spot; the item-cast check; the ally rule (the wearer or a player of its
// group or raid, alive, never hostile or charmed); the helpful-spell rule (self-only spells, item casts, dead or
// hostile targets); the hit proc rule and the Hand's charge rule (one charge per cast); Second Helping's below-half
// check (HealthUnderPct, the lockout, a killing blow); the area cap.
#include "../src/RazorfenDowns/RazorfenDownsItemsLogic.h"
#include "check.h"
#include <array>
#include <cstdint>
#include <initializer_list>

using namespace RazorfenDownsItems;

namespace
{
    PayoutTarget Enemy()
    {
        PayoutTarget t;
        t.exists = true;
        t.alive = true;
        t.attackable = true;
        t.inCombat = true;
        return t;
    }

    ProcCast Own()
    {
        ProcCast c;
        c.actorIsWearer = true;
        c.wearerAlive = true;
        return c;
    }

    AllyTarget GroupMate()
    {
        AllyTarget a;
        a.exists = true;
        a.alive = true;
        a.player = true;
        a.groupMember = true;
        return a;
    }

    HelpfulCast Helpful()
    {
        HelpfulCast h;
        h.cast = Own();
        h.targetExists = true;
        h.targetAlive = true;
        h.targetFriendly = true;
        return h;
    }

    MealState Hungry()
    {
        MealState m;
        m.wearerAlive = true;
        m.belowThreshold = true;
        return m;
    }

    CastStamp Stamp(void const* spell, std::uint32_t id, std::uint8_t count, std::uint64_t moment)
    {
        return CastStamp{ spell, id, count, moment };
    }

    void TestIds()
    {
        CHECK(kSpellsRazorfenDownsItems.first == 218860u && kSpellsRazorfenDownsItems.last == 218939u);
        CHECK(kSpellsListEffects.first == 218860u && kSpellsListEffects.last == 218889u);
        CHECK(kSpellsHardModeEffects.first == 218890u && kSpellsHardModeEffects.last == 218914u);
        CHECK(kSpellsListDeclared.first == 218860u && kSpellsListDeclared.last == 218870u);
        CHECK(kCreaturesRazorfenDownsItems.first == 301375u && kCreaturesRazorfenDownsItems.last == 301379u);
        CHECK(kSpellsListEffects.last < kSpellsHardModeEffects.first);
        CHECK(kSpellsListEffects.Contains(kSpellsListDeclared.first));
        CHECK(kSpellsListEffects.Contains(kSpellsListDeclared.last));

        std::uint32_t expected = kSpellsListDeclared.first;
        for (std::uint32_t id : { SPELL_CINDER_OF_THE_QUENCHED_IDOL, SPELL_CINDER_GOUT_OF_FLAME, SPELL_SECOND_HELPING,
                 SPELL_SECOND_HELPING_MEAL, SPELL_SECOND_HELPING_FULL, SPELL_HAND_OF_THE_COLDBRINGER,
                 SPELL_HAND_SHATTER, SPELL_GLUTTONS_CLEAVER, SPELL_CLEAVER_REND, SPELL_COLDRAGE_DAGGER,
                 SPELL_COLDRAGE_FROSTBOLT })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsListDeclared.Contains(id));
            CHECK(kSpellsListEffects.Contains(id));
            CHECK(kSpellsRazorfenDownsItems.Contains(id));
            CHECK(!kSpellsHardModeEffects.Contains(id));    // the hard mode items (RFDG-HM)
            CHECK(!(id >= 218915u && id <= 218939u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
            CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
            CHECK(!(id >= 218760u && id <= 218859u));       // the Blackfathom Deeps gear
            CHECK(id < 221600u);                            // the dungeon build's `razorfen_downs` spells
        }
        CHECK(expected == 218871u);
        // not ours: stock spells only (never an id inside a reservation or a copy pool: a spare may be declared later
        // and the write run mints in the pools). 18075 and 13439 are the stock procs the rebuilt ones replace.
        for (std::uint32_t stock : { 845u, 42842u, 18075u, 13439u })
        {
            CHECK(!kSpellsRazorfenDownsItems.Contains(stock));
            CHECK(!kSpellsListDeclared.Contains(stock));
        }
        // the slice edges (BFDG-R N1: probe outside, never a spare)
        CHECK(!kSpellsRazorfenDownsItems.Contains(218859u));
        CHECK(!kSpellsRazorfenDownsItems.Contains(218940u));
    }

    void TestOneRollPerCast()
    {
        int const a = 0;
        int const b = 0;
        CastStamp rolled;
        CHECK(TakeRoll(rolled, Stamp(&a, 100, 1, 5000)));       // the first target of a cast rolls
        CHECK(!TakeRoll(rolled, Stamp(&a, 100, 1, 5000)));      // its second target does not
        CHECK(TakeRoll(rolled, Stamp(&a, 100, 2, 5000)));       // the next cast (cast count) rolls
        CHECK(TakeRoll(rolled, Stamp(&b, 100, 2, 5000)));       // another Spell object rolls
        CHECK(TakeRoll(rolled, Stamp(&b, 100, 2, 6000)));       // an address reused later rolls
        CHECK(TakeRoll(rolled, Stamp(&b, 101, 2, 6000)));       // another spell id rolls
        // an event without a spell (an auto attack) is always its own attempt
        CHECK(TakeRoll(rolled, CastStamp{}));
        CHECK(TakeRoll(rolled, CastStamp{}));
        CHECK(!SameCast(CastStamp{}, CastStamp{}));
        // a delayed spell keeps its launch moment for every target it reaches later
        CHECK(CastMoment(4000, 9000) == 4000u);
        CHECK(CastMoment(0, 9000) == 9000u);
    }

    void TestFiltersBeforeTheRoll()
    {
        // RKG-R m2: a cleave whose first target is refused (a sheep) still rolls for its second
        int const cleave = 0;
        CastStamp rolled;
        PayoutTarget sheep = Enemy();
        sheep.breakableCrowdControl = true;
        CHECK(!HitProcRolls(rolled, Stamp(&cleave, 7, 1, 100), Own(), sheep));
        CHECK(HitProcRolls(rolled, Stamp(&cleave, 7, 1, 100), Own(), Enemy()));
        CHECK(!HitProcRolls(rolled, Stamp(&cleave, 7, 1, 100), Own(), Enemy()));   // its third: the roll is spent
        // an item's spell never spends the roll either: the wearer's next own cast still rolls
        int const grenade = 0;
        int const strike = 0;
        ProcCast item = Own();
        item.fromItem = true;
        CHECK(!HitProcRolls(rolled, Stamp(&grenade, 8, 1, 200), item, Enemy()));
        CHECK(HitProcRolls(rolled, Stamp(&strike, 9, 1, 200), Own(), Enemy()));
    }

    void TestPayoutTarget()
    {
        CHECK(PayoutReaches(Enemy()));
        PayoutTarget t = Enemy();
        t.exists = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.alive = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.attackable = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.inCombat = false;                                     // a bonus never pulls
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.breakableCrowdControl = true;                         // a sheep, a sap
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.playerSide = true;                                    // a player, a pet, a charmed unit
        CHECK(!PayoutReaches(t));
        CHECK(AreaEnemyHolds(Enemy(), true));
        CHECK(!AreaEnemyHolds(Enemy(), false));                 // behind a wall from the spot
        CHECK(!AreaEnemyHolds(t, true));
    }

    void TestProcCast()
    {
        CHECK(WearersOwnCast(Own()));
        ProcCast c = Own();
        c.actorIsWearer = false;                                // another unit's hit
        CHECK(!WearersOwnCast(c));
        c = Own();
        c.wearerAlive = false;
        CHECK(!WearersOwnCast(c));
        c = Own();
        c.fromItem = true;                                      // an item's spell (RKG-R nit 10)
        CHECK(!WearersOwnCast(c));
    }

    void TestAllyTarget()
    {
        CHECK(AllyReaches(GroupMate()));
        AllyTarget self;
        self.exists = true;
        self.alive = true;
        self.isWearer = true;                                   // the wearer, grouped or not
        CHECK(AllyReaches(self));
        AllyTarget a = GroupMate();
        a.groupMember = false;                                  // a stranger
        CHECK(!AllyReaches(a));
        a = GroupMate();
        a.player = false;                                       // a pet or a guardian
        CHECK(!AllyReaches(a));
        a = GroupMate();
        a.alive = false;
        CHECK(!AllyReaches(a));
        a = GroupMate();
        a.exists = false;
        CHECK(!AllyReaches(a));
        a = GroupMate();
        a.hostile = true;
        CHECK(!AllyReaches(a));
        a = GroupMate();
        a.charmed = true;                                       // a mind-controlled group member
        CHECK(!AllyReaches(a));
        self.charmed = true;
        CHECK(!AllyReaches(self));
    }

    void TestHelpfulCast()
    {
        CHECK(IsHelpfulCast(Helpful()));
        HelpfulCast h = Helpful();
        h.selfOnlySpell = true;                                 // a seal, a form, a mount
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.cast.fromItem = true;                                 // a potion, a Use
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.cast.actorIsWearer = false;
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.targetExists = false;
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.targetAlive = false;
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.targetFriendly = false;
        CHECK(!IsHelpfulCast(h));

        // self-only: every present effect on the caster or no target
        std::array<EffectTargets, kMaxSpellEffects> effects{};
        CHECK(!IsSelfOnlySpell(effects));                       // no effect at all is not a self-only spell
        effects[0] = EffectTargets{ true, kTargetUnitCaster, kTargetNone };
        CHECK(IsSelfOnlySpell(effects));
        effects[1] = EffectTargets{ true, kTargetNone, kTargetNone };
        CHECK(IsSelfOnlySpell(effects));
        effects[2] = EffectTargets{ true, 21u, kTargetNone };   // TARGET_UNIT_TARGET_ALLY
        CHECK(!IsSelfOnlySpell(effects));
        effects[2] = EffectTargets{ false, 21u, kTargetNone };  // an absent effect does not count
        CHECK(IsSelfOnlySpell(effects));
        effects[1] = EffectTargets{ true, kTargetUnitCaster, 31u };     // an area around the caster reaches others
        CHECK(!IsSelfOnlySpell(effects));
        CHECK(IsCasterOnlyTarget(kTargetNone) && IsCasterOnlyTarget(kTargetUnitCaster) && !IsCasterOnlyTarget(25u));
    }

    void TestHitProc()
    {
        // G10 A / G5 A: the wearer's own hit on an enemy a payout may reach
        CHECK(HitCounts(Own(), Enemy()));
        ProcCast pet = Own();
        pet.actorIsWearer = false;                              // the wearer's pet's swing
        CHECK(!HitCounts(pet, Enemy()));
        PayoutTarget idle = Enemy();
        idle.inCombat = false;
        CHECK(!HitCounts(Own(), idle));
        PayoutTarget duel = Enemy();
        duel.playerSide = true;
        CHECK(!HitCounts(Own(), duel));
        // each auto attack (no spell) is its own attempt
        CastStamp rolled;
        CHECK(HitProcRolls(rolled, CastStamp{}, Own(), Enemy()));
        CHECK(HitProcRolls(rolled, CastStamp{}, Own(), Enemy()));
        // a dead wearer's last swing rolls nothing
        ProcCast dead = Own();
        dead.wearerAlive = false;
        CHECK(!HitProcRolls(rolled, CastStamp{}, dead, Enemy()));
    }

    void TestHandCharges()
    {
        // G11 A: a true HitProcRolls is a proc at 100%, so the engine spends one charge. Three charges: an Arcane
        // Explosion hitting four enemies spends one (its first that passes), a Multi-Shot whose first target is
        // sheeped spends one on its second, and two single hits spend the last; a damaging spell from an item spends
        // none. (Blizzard's ticks are triggered casts: they never reach the check.)
        int const arcaneExplosion = 0;
        int const multiShot = 0;
        int const bolt = 0;
        int const grenade = 0;
        CastStamp rolled;
        int charges = 3;
        auto spend = [&](CastStamp const& stamp, ProcCast const& cast, PayoutTarget const& victim)
        {
            if (charges > 0 && HitProcRolls(rolled, stamp, cast, victim))
                --charges;
        };
        PayoutTarget sheep = Enemy();
        sheep.breakableCrowdControl = true;
        for (int target = 0; target < 4; ++target)
            spend(Stamp(&arcaneExplosion, 1449, 1, 1000), Own(), Enemy());
        CHECK(charges == 2);
        spend(Stamp(&multiShot, 11, 1, 2000), Own(), sheep);
        CHECK(charges == 2);                                    // the sheep spends nothing
        spend(Stamp(&multiShot, 11, 1, 2000), Own(), Enemy());
        spend(Stamp(&multiShot, 11, 1, 2000), Own(), Enemy());
        CHECK(charges == 1);
        ProcCast item = Own();
        item.fromItem = true;
        spend(Stamp(&grenade, 12, 1, 3000), item, Enemy());
        CHECK(charges == 1);                                    // an item's spell spends nothing
        spend(CastStamp{}, Own(), Enemy());                     // an auto attack
        CHECK(charges == 0);
        spend(Stamp(&bolt, 13, 1, 4000), Own(), Enemy());
        CHECK(charges == 0);                                    // the buff is gone at 0
    }

    void TestSecondHelping()
    {
        // HealthUnderPct, the engine's Unit::HealthBelowPct
        CHECK(HealthUnderPct(4999, 10000, 50));
        CHECK(!HealthUnderPct(5000, 10000, 50));                // exactly half is not below half
        CHECK(HealthUnderPct(1, 10000, 50));
        CHECK(!HealthUnderPct(0, 10000, 0));                    // a missing threshold rings nothing
        CHECK(!HealthUnderPct(0, 10000, -5));
        CHECK(!HealthUnderPct(2, 5, 50));                       // 5 x 50 / 100 rounds down to 2: 2 is not below
        CHECK(HealthUnderPct(1, 5, 50));
        CHECK(HealthUnderPct(4000000000u, 4294967295u, 100));   // no overflow on a huge pool

        CHECK(MealServes(Hungry()));
        MealState m = Hungry();
        m.wearerAlive = false;                                  // a killing blow never feeds it
        CHECK(!MealServes(m));
        m = Hungry();
        m.belowThreshold = false;
        CHECK(!MealServes(m));
        m = Hungry();
        m.full = true;                                          // the lockout is up
        CHECK(!MealServes(m));
    }

    void TestCap()
    {
        CHECK(CappedCount(3, 5) == 3u);
        CHECK(CappedCount(5, 5) == 5u);
        CHECK(CappedCount(9, 5) == 5u);
        CHECK(CappedCount(9, 0) == 9u);                         // 0 = no cap
        CHECK(CappedCount(0, 5) == 0u);
    }
}

int main()
{
    TestIds();
    TestOneRollPerCast();
    TestFiltersBeforeTheRoll();
    TestPayoutTarget();
    TestProcCast();
    TestAllyTarget();
    TestHelpfulCast();
    TestHitProc();
    TestHandCharges();
    TestSecondHelping();
    TestCap();
    return Report("razorfen_downs_items_test");
}
