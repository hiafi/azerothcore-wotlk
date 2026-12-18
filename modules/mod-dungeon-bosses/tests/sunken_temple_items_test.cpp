// Host tests for SunkenTempleItemsLogic.h and SunkenTempleItemsCommon.h (the Sunken Temple gear stage, STG-FX): the
// ids sit in the `sunken_temple_items` reservation's list slice and clear the hard mode slice, the item spell copy
// pools and the build's planned `sunken_temple` block; the once-per-cast roll taken after the filters (a refused first
// target never spends it); the payout rule (in combat, no breakable crowd control, never a player-side unit); the
// item-cast check; the ally and helpful-spell rules the hard mode items share; the hit proc rule; the Vial's jump
// pick (the nearest other enemy a payout may reach that the enemy hit can see, never the enemy hit itself); the
// helper's clock (the whelp's target found again each tick, selection first; the strike needs the wearer still there,
// the whelp present and in sight; the whelp's life and strike count); the deferred payout's place check.
#include "../src/SunkenTemple/SunkenTempleItemsLogic.h"
#include "check.h"
#include <array>
#include <cstdint>
#include <initializer_list>

using namespace SunkenTempleItems;

static PayoutTarget Enemy()
{
    PayoutTarget t;
    t.exists = true;
    t.alive = true;
    t.attackable = true;
    t.inCombat = true;
    return t;
}

static ProcCast Own()
{
    ProcCast c;
    c.actorIsWearer = true;
    c.wearerAlive = true;
    return c;
}

static AllyTarget GroupMate()
{
    AllyTarget a;
    a.exists = true;
    a.alive = true;
    a.player = true;
    a.groupMember = true;
    return a;
}

static HelpfulCast Helpful()
{
    HelpfulCast h;
    h.cast = Own();
    h.targetExists = true;
    h.targetAlive = true;
    h.targetFriendly = true;
    return h;
}

static CastStamp Stamp(void const* spell, std::uint32_t id, std::uint8_t count, std::uint64_t moment)
{
    return CastStamp{ spell, id, count, moment };
}

static JumpCandidate Candidate(float distanceSq)
{
    JumpCandidate c;
    c.state = Enemy();
    c.inSightOfEnemyHit = true;
    c.distanceSq = distanceSq;
    return c;
}

static HelperStrike Strike()
{
    HelperStrike s;
    s.wearerStillThere = true;
    s.helperPresent = true;
    s.helperSeesTarget = true;
    s.pick = HelperPick::Selection;
    return s;
}

static void TestIds()
{
    CHECK(kSpellsSunkenTempleItems.first == 223100u && kSpellsSunkenTempleItems.last == 223199u);
    CHECK(kSpellsListEffects.first == 223100u && kSpellsListEffects.last == 223139u);
    CHECK(kSpellsHardModeEffects.first == 223140u && kSpellsHardModeEffects.last == 223179u);
    CHECK(kSpellsListDeclared.first == 223100u && kSpellsListDeclared.last == 223116u);
    CHECK(kCreaturesSunkenTempleItems.first == 301385u && kCreaturesSunkenTempleItems.last == 301389u);
    CHECK(kCreaturesListEffects.first == 301385u && kCreaturesListEffects.last == 301385u);
    CHECK(kCreaturesHardModeEffects.first == 301386u && kCreaturesHardModeEffects.last == 301386u);
    CHECK(kSpellsListEffects.last < kSpellsHardModeEffects.first);
    CHECK(kSpellsListEffects.Contains(kSpellsListDeclared.first));
    CHECK(kSpellsListEffects.Contains(kSpellsListDeclared.last));
    std::uint32_t expected = kSpellsListDeclared.first;
    for (std::uint32_t id : { SPELL_SMOLDERING_CLAW, SPELL_SMOLDERING_CLAW_FIREBALL, SPELL_FIREBREATHER,
             SPELL_FIREBREATHER_FIREBALL, SPELL_DRAKEFANG_BUTCHER, SPELL_DRAKEFANG_REND, SPELL_BLADE_OF_THE_WRETCHED,
             SPELL_BLADE_CORRUPTION, SPELL_FIST_OF_THE_DAMNED, SPELL_FIST_DRAIN_LIFE, SPELL_VIAL_OF_CORRUPTED_BLOOD,
             SPELL_VIAL_CORRUPTED_BLOOD, SPELL_DRAGONS_CALL, SPELL_DRAGONS_CALL_WHELP, SPELL_EMERALD_BREATH,
             SPELL_EMERALD_BREATH_LOOK, SPELL_SHED_SCALE_OF_THE_DREAMER })
    {
        CHECK(id == expected);                          // contiguous, in declaration order
        ++expected;
        CHECK(kSpellsListDeclared.Contains(id));
        CHECK(kSpellsListEffects.Contains(id));
        CHECK(kSpellsSunkenTempleItems.Contains(id));
        CHECK(IsItemSpell(id));                         // a base id is its own base
        CHECK(BaseOf(id) == id);
        CHECK(!kSpellsHardModeEffects.Contains(id));    // the hard mode items (STG-HM)
        CHECK(!(id >= 223180u && id <= 223199u));       // the reservation's spare
        CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
        CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
        CHECK(!(id >= 220000u && id <= 220399u));       // ... its third (item_copies_2)
        CHECK(!(id >= 223200u && id <= 223599u));       // ... and its fourth (item_copies_3)
        CHECK(!(id >= 222300u && id <= 223099u));       // the Maraudon build
        CHECK(id < 223600u);                            // the dungeon build's planned `sunken_temple` spells
    }
    CHECK(expected == 223117u);
    CHECK(NPC_EMERALD_DRAGON_WHELP == kCreaturesListEffects.first);
    CHECK(kCreaturesSunkenTempleItems.Contains(NPC_EMERALD_DRAGON_WHELP));
    CHECK(!kCreaturesHardModeEffects.Contains(NPC_EMERALD_DRAGON_WHELP));
    CHECK(kVialJumpRadiusEffect == 1u);                 // EFFECT_1: the Vial's second effect carries the radius
    // not ours: the stock procs the rebuilt ones replace (G11 A) and other stock spells. A spare id is never probed (it
    // may be declared later and the write run mints in the pools).
    for (std::uint32_t stock : { 15662u, 16413u, 14118u, 18088u, 18084u, 13049u, 24328u, 9591u, 845u, 42842u })
    {
        CHECK(!kSpellsSunkenTempleItems.Contains(stock));
        CHECK(!kSpellsListDeclared.Contains(stock));
        CHECK(!IsItemSpell(stock));
        CHECK(BaseOf(stock) == 0u);
    }
    CHECK(!IsItemSpell(0u));
    // the slice edges (BFDG-R N1: probe outside, never a spare)
    CHECK(!kSpellsSunkenTempleItems.Contains(223099u));
    CHECK(!kSpellsSunkenTempleItems.Contains(223200u));
    CHECK(!kCreaturesSunkenTempleItems.Contains(301384u));
    CHECK(!kCreaturesSunkenTempleItems.Contains(301390u));
}

static void TestOneRollPerCast()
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

static void TestFiltersBeforeTheRoll()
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
    CHECK(!HitProcRolls(rolled, Stamp(&grenade, 845, 1, 200), item, Enemy()));
    CHECK(HitProcRolls(rolled, Stamp(&strike, 9, 1, 200), Own(), Enemy()));
}

static void TestPayoutTarget()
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
    CHECK(!AreaEnemyHolds(Enemy(), false));
    CHECK(!AreaEnemyHolds(t, true));
}

static void TestProcCast()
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

static void TestAllyTarget()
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
    a.hostile = true;
    CHECK(!AllyReaches(a));
    a = GroupMate();
    a.charmed = true;                                       // a mind-controlled group member
    CHECK(!AllyReaches(a));
}

static void TestHelpfulCast()
{
    CHECK(IsHelpfulCast(Helpful()));
    HelpfulCast h = Helpful();
    h.selfOnlySpell = true;                                 // a seal, a form, a mount
    CHECK(!IsHelpfulCast(h));
    h = Helpful();
    h.cast.fromItem = true;                                 // a potion, a Use
    CHECK(!IsHelpfulCast(h));
    h = Helpful();
    h.targetAlive = false;
    CHECK(!IsHelpfulCast(h));
    h = Helpful();
    h.targetFriendly = false;
    CHECK(!IsHelpfulCast(h));
    // self-only: every present effect on the caster or no target
    std::array<EffectTargets, kMaxSpellEffects> effects{};
    CHECK(!IsSelfOnlySpell(effects));                       // no effect at all
    effects[0] = EffectTargets{ true, kTargetUnitCaster, kTargetNone };
    CHECK(IsSelfOnlySpell(effects));
    effects[1] = EffectTargets{ true, 21u, kTargetNone };   // TARGET_UNIT_TARGET_ALLY
    CHECK(!IsSelfOnlySpell(effects));
}

static void TestHitProc()
{
    CHECK(HitCounts(Own(), Enemy()));
    ProcCast c = Own();
    c.fromItem = true;
    CHECK(!HitCounts(c, Enemy()));
    PayoutTarget t = Enemy();
    t.inCombat = false;
    CHECK(!HitCounts(Own(), t));
    CastStamp rolled;
    CHECK(HitProcRolls(rolled, CastStamp{}, Own(), Enemy()));          // each auto attack rolls
    CHECK(HitProcRolls(rolled, CastStamp{}, Own(), Enemy()));
}

static void TestJump()
{
    // the nearest candidate that holds wins; the enemy hit, an out-of-sight one and a refused one never do
    std::array<JumpCandidate, 5> c{ Candidate(0.0f), Candidate(9.0f), Candidate(4.0f), Candidate(1.0f),
        Candidate(16.0f) };
    c[0].isEnemyHit = true;                                 // the infection's own target: never the jump
    c[3].inSightOfEnemyHit = false;                         // behind a pillar from the enemy hit
    CHECK(!JumpHolds(c[0]));
    CHECK(!JumpHolds(c[3]));
    CHECK(JumpHolds(c[2]));
    CHECK(PickJump(c.data(), c.size()) == 2u);
    c[2].state.breakableCrowdControl = true;                // a sheep: skipped
    CHECK(PickJump(c.data(), c.size()) == 1u);
    c[1].state.inCombat = false;                            // a mob not yet pulled: skipped (a bonus never pulls)
    CHECK(PickJump(c.data(), c.size()) == 4u);
    c[4].state.playerSide = true;                           // a player's pet: skipped
    CHECK(PickJump(c.data(), c.size()) == c.size());        // none: no jump
    CHECK(PickJump(c.data(), 0) == 0u);
    // ties keep the first found
    std::array<JumpCandidate, 2> tie{ Candidate(4.0f), Candidate(4.0f) };
    CHECK(PickJump(tie.data(), tie.size()) == 0u);
}

static void TestHelperClock()
{
    // the target is found again each tick: the wearer's selection first, else its victim, each only if a payout may
    // reach it
    PayoutTarget none;
    CHECK(PickHelperTarget(Enemy(), Enemy()) == HelperPick::Selection);
    CHECK(PickHelperTarget(none, Enemy()) == HelperPick::Victim);
    PayoutTarget friendly = Enemy();
    friendly.attackable = false;                            // a caster healing a friend: the victim instead
    CHECK(PickHelperTarget(friendly, Enemy()) == HelperPick::Victim);
    PayoutTarget dead = Enemy();
    dead.alive = false;                                     // the target died: the whelp stops on it at once
    CHECK(PickHelperTarget(dead, none) == HelperPick::None);
    PayoutTarget left = Enemy();
    left.inCombat = false;                                  // it left combat
    CHECK(PickHelperTarget(left, left) == HelperPick::None);
    PayoutTarget sheep = Enemy();
    sheep.breakableCrowdControl = true;                     // it went under a breakable crowd control
    CHECK(PickHelperTarget(sheep, sheep) == HelperPick::None);
    // a strike needs everything
    CHECK(HelperStrikes(Strike()));
    HelperStrike s = Strike();
    s.pick = HelperPick::Victim;
    CHECK(HelperStrikes(s));
    s = Strike();
    s.wearerStillThere = false;                             // the wearer left the instance
    CHECK(!HelperStrikes(s));
    s = Strike();
    s.helperPresent = false;                                // the whelp was replaced or gone: one whelp per wearer
    CHECK(!HelperStrikes(s));
    s = Strike();
    s.helperSeesTarget = false;
    CHECK(!HelperStrikes(s));
    s = Strike();
    s.pick = HelperPick::None;
    CHECK(!HelperStrikes(s));
    // the whelp lives the clock plus a tail; a full clock of 10 sec at 2 sec is 5 breaths
    CHECK(HelperLifeMs(10000) == 11000u);
    CHECK(HelperLifeMs(0) == kHelperTailMs);
    CHECK(HelperLifeMs(-1) == kHelperTailMs);
    CHECK(HelperStrikeCount(10000, 2000) == 5u);
    CHECK(HelperStrikeCount(10000, 0) == 0u);
    CHECK(HelperStrikeCount(-1, 2000) == 0u);
}

static void TestPlace()
{
    Place const set{ 109u, 7u };
    CHECK(StillOn(true, set, Place{ 109u, 7u }));
    CHECK(!StillOn(false, set, Place{ 109u, 7u }));         // logged out
    CHECK(!StillOn(true, set, Place{ 109u, 8u }));          // another instance of the temple
    CHECK(!StillOn(true, set, Place{ 0u, 0u }));            // hearthed out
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
    TestJump();
    TestHelperClock();
    TestPlace();
    return Report("sunken_temple_items_test");
}
