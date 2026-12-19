// Host tests for SunkenTempleHardModeItemsLogic.h (the Sunken Temple gear stage, STG-HM): the ids sit in the
// `sunken_temple_items` reservation's hard mode slice and clear the list slice, the item spell copy pools and the
// build's planned `sunken_temple` block; IsItemSpell (the Haunting Mark skip) in both write states; the hit rule of
// Waking Nightmare and the Seal (filters before the one roll); the Lid's sleep then raise; the below-a-third check and
// its lockout (the Shroud and the Band); the Seal's steps; the Torc's helpful-spell and ally rule and the ward's spell
// power; the Fetish's crit filter, its one check per cast and its refresh.
#include "../src/SunkenTemple/SunkenTempleHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace SunkenTempleHardModeItems;

static PayoutTarget Enemy()
{
    PayoutTarget enemy;
    enemy.exists = true;
    enemy.alive = true;
    enemy.attackable = true;
    enemy.inCombat = true;
    enemy.breakableCrowdControl = false;
    enemy.playerSide = false;
    return enemy;
}

static ProcCast Own()
{
    ProcCast cast;
    cast.actorIsWearer = true;
    cast.wearerAlive = true;
    cast.fromItem = false;
    return cast;
}

static HelpfulCast Helpful()
{
    HelpfulCast helpful;
    helpful.cast = Own();
    helpful.selfOnlySpell = false;
    helpful.targetExists = true;
    helpful.targetAlive = true;
    helpful.targetFriendly = true;
    return helpful;
}

static AllyTarget Ally()
{
    AllyTarget ally;
    ally.exists = true;
    ally.alive = true;
    ally.isWearer = false;
    ally.player = true;
    ally.groupMember = true;
    ally.hostile = false;
    ally.charmed = false;
    return ally;
}

// A cast's stamp: `tag` stands for the Spell object's address (static anchors, so each tag is its own object).
static CastStamp Stamp(int tag, std::uint32_t spellId, std::uint8_t count, std::uint64_t moment)
{
    static int const anchors[8] = {};
    return CastStamp{ &anchors[tag % 8], spellId, count, moment };
}

static void TestIds()
{
    CHECK(kSpellsSunkenTempleItems.first == 223100u && kSpellsSunkenTempleItems.last == 223199u);
    CHECK(kSpellsHardModeEffects.first == 223140u && kSpellsHardModeEffects.last == 223179u);
    CHECK(kSpellsHardModeDeclared.first == 223140u && kSpellsHardModeDeclared.last == 223158u);
    CHECK(kCreaturesHardModeEffects.first == 301386u && kCreaturesHardModeEffects.last == 301386u);
    CHECK(kCreaturesHardModeEffects.Contains(NPC_NIGHTMARE_WHELP));
    CHECK(kCreaturesSunkenTempleItems.Contains(NPC_NIGHTMARE_WHELP));
    CHECK(!kCreaturesListEffects.Contains(NPC_NIGHTMARE_WHELP));

    std::uint32_t expected = kSpellsHardModeEffects.first;
    for (std::uint32_t id : { SPELL_THE_DREAMERS_LID, SPELL_WIDE_AWAKE, SPELL_WAKING_NIGHTMARE,
             SPELL_WAKING_NIGHTMARE_WHELP, SPELL_NIGHTMARE_BOLT, SPELL_NIGHTMARE_BOLT_LOOK,
             SPELL_SHROUD_OF_THE_GREEN_FLIGHT, SPELL_FADE_INTO_THE_DREAM, SPELL_DREAM_SPENT,
             SPELL_SEAL_OF_THE_FIRST_CHAIN, SPELL_LASH_OF_THE_FIRST_CHAIN, SPELL_FIRST_CHAIN,
             SPELL_BAND_OF_THE_BANISHED, SPELL_UNBOUND, SPELL_BOUND_AGAIN, SPELL_JAILERS_TORC, SPELL_JAILERS_WARD,
             SPELL_BLOODLETTERS_FETISH, SPELL_BLOODLETTING })
    {
        CHECK(id == expected);                          // contiguous, in declaration order
        ++expected;
        CHECK(kSpellsHardModeEffects.Contains(id));
        CHECK(kSpellsHardModeDeclared.Contains(id));
        CHECK(kSpellsSunkenTempleItems.Contains(id));
        CHECK(!kSpellsListEffects.Contains(id));        // FX's list effects
        CHECK(!(id >= 223180u && id <= 223199u));       // the reservation's spare
        CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
        CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
        CHECK(!(id >= 220000u && id <= 220399u));       // ... its third (item_copies_2)
        CHECK(!(id >= 223200u && id <= 223599u));       // ... and its fourth (item_copies_3)
        CHECK(!(id >= 222300u && id <= 223099u));       // the Maraudon build
        CHECK(id < 223600u);                            // the dungeon build's planned `sunken_temple` spells
    }
    CHECK(expected == kSpellsHardModeDeclared.last + 1);
}

static void TestIsItemSpell()
{
    // not ours: stock spells (845 Cleave, 42842 Frostbolt)
    CHECK(!IsItemSpell(845u) && !IsItemSpell(42842u));
    CHECK(IsItemSpell(SPELL_LASH_OF_THE_FIRST_CHAIN));  // the lash (the Haunting Mark skip)
    CHECK(IsItemSpell(SPELL_BLOODLETTING));
    // every copy the generated table holds of a declared spell (none before the write run, the tier copies after it)
    // is ours; a copy of another stage's spell is not
    for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
        CHECK(IsItemSpell(copy.copy) == IsDeclared(copy.base));
}

static void TestEnemyHitRolls()
{
    // the wearer's own landed hit on an enemy a payout may reach rolls once per cast
    CastStamp rolled;
    CastStamp const cleave = Stamp(1, 845, 1, 5000);
    CHECK(EnemyHitRolls(rolled, cleave, Own(), Enemy()));
    CHECK(!EnemyHitRolls(rolled, cleave, Own(), Enemy()));      // the cleave's second enemy
    CHECK(EnemyHitRolls(rolled, Stamp(1, 845, 2, 6000), Own(), Enemy()));   // the next cast
    CHECK(EnemyHitRolls(rolled, CastStamp{}, Own(), Enemy()));  // auto attacks: each its own attempt
    CHECK(EnemyHitRolls(rolled, CastStamp{}, Own(), Enemy()));

    // filters first: a refused first enemy never spends the cast's roll
    CastStamp arcane;
    CastStamp const explosion = Stamp(2, 42921, 1, 7000);
    PayoutTarget sheep = Enemy();
    sheep.breakableCrowdControl = true;
    CHECK(!EnemyHitRolls(arcane, explosion, Own(), sheep));
    CHECK(EnemyHitRolls(arcane, explosion, Own(), Enemy()));
    CHECK(!EnemyHitRolls(arcane, explosion, Own(), Enemy()));

    // the mutations
    CastStamp fresh;
    ProcCast item = Own();
    item.fromItem = true;
    CHECK(!EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), item, Enemy()));        // an item's spell
    ProcCast other = Own();
    other.actorIsWearer = false;
    CHECK(!EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), other, Enemy()));       // another unit's
    ProcCast dead = Own();
    dead.wearerAlive = false;
    CHECK(!EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), dead, Enemy()));
    PayoutTarget calm = Enemy();
    calm.inCombat = false;
    CHECK(!EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), Own(), calm));          // a bonus never pulls
    PayoutTarget pet = Enemy();
    pet.playerSide = true;
    CHECK(!EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), Own(), pet));           // never player side
    PayoutTarget corpse = Enemy();
    corpse.alive = false;
    CHECK(!EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), Own(), corpse));
    CHECK(!EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), Own(), PayoutTarget{}));
    CHECK(EnemyHitRolls(fresh, Stamp(3, 1, 1, 1), Own(), Enemy()));        // the refusals spent nothing
}

static void TestLidSleepThenRaise()
{
    CHECK(LidRaises(true, true, true));                 // the 2 sec ran out, alive, still there: awake
    CHECK(!LidRaises(false, true, true));               // dispelled, cancelled, removed at a death or a logout
    CHECK(!LidRaises(true, false, true));               // dead by the time the queue runs
    CHECK(!LidRaises(true, true, false));               // teleported out of the instance
}

static void TestBelowAThird()
{
    // the engine's HealthBelowPct: under the share, rounded down
    CHECK(HealthUnderPct(3299, 10000, 33));
    CHECK(!HealthUnderPct(3300, 10000, 33));
    CHECK(HealthUnderPct(1, 10000, 33));
    CHECK(!HealthUnderPct(1, 10000, 0));                // no threshold, never
    CHECK(!HealthUnderPct(0, 0, 33));
    CHECK(HealthUnderPct(4000000000u, 4294967295u, 100));   // no overflow on a huge pool

    BelowAThird state;
    state.wearerAlive = true;
    state.belowThreshold = true;
    state.lockedOut = false;
    CHECK(BelowAThirdFires(state));                     // the hit that leaves you below a third
    BelowAThird locked = state;
    locked.lockedOut = true;
    CHECK(!BelowAThirdFires(locked));                   // its own lockout up: once every 2 min
    BelowAThird above = state;
    above.belowThreshold = false;
    CHECK(!BelowAThirdFires(above));                    // still above a third
    BelowAThird dead = state;
    dead.wearerAlive = false;
    CHECK(!BelowAThirdFires(dead));                     // a killing blow never fires it
    CHECK(!BelowAThirdFires(BelowAThird{}));
}

static void TestSealSteps()
{
    // G19 A: +50% a step, three steps at most: 100 / 150 / 200 / 250%
    CHECK(SealBonusPct(0, 50, 3) == 100);
    CHECK(SealBonusPct(1, 50, 3) == 150);
    CHECK(SealBonusPct(2, 50, 3) == 200);
    CHECK(SealBonusPct(3, 50, 3) == 250);
    CHECK(SealBonusPct(4, 50, 3) == 250);               // never past the cap
    CHECK(SealBonusPct(-1, 50, 3) == 100);
    CHECK(SealBonusPct(2, 0, 3) == 100);                // no step read: the plain lash
    CHECK(LashDamage(178, 100) == 178);
    CHECK(LashDamage(178, 150) == 267);
    CHECK(LashDamage(178, 250) == 445);
    CHECK(LashDamage(0, 250) == 0);                     // an immune or absorbed nothing stays nothing
    CHECK(LashDamage(800000000, 250) == 2000000000);    // 64-bit arithmetic: no overflow on the way
}

static void TestWardRolls()
{
    CastStamp rolled;
    CHECK(WardRolls(rolled, Stamp(1, 2061, 1, 1), Helpful(), Ally()));     // a Flash Heal on a group member
    AllyTarget self = Ally();
    self.isWearer = true;
    self.groupMember = false;
    CastStamp selfRolled;
    CHECK(WardRolls(selfRolled, Stamp(2, 2061, 1, 1), Helpful(), self));   // on yourself counts

    // filters first: a Chain Heal whose first target is refused still rolls for a later one
    CastStamp chainRolled;
    CastStamp const chain = Stamp(3, 1064, 1, 9000);
    AllyTarget stranger = Ally();
    stranger.groupMember = false;
    CHECK(!WardRolls(chainRolled, chain, Helpful(), stranger));            // not in the group or raid
    CHECK(WardRolls(chainRolled, chain, Helpful(), Ally()));
    CHECK(!WardRolls(chainRolled, chain, Helpful(), Ally()));              // one roll per cast

    // the mutations
    CastStamp fresh;
    HelpfulCast selfOnly = Helpful();
    selfOnly.selfOnlySpell = true;
    CHECK(!WardRolls(fresh, Stamp(4, 1, 1, 1), selfOnly, Ally()));         // a seal, a form, a mount
    HelpfulCast item = Helpful();
    item.cast.fromItem = true;
    CHECK(!WardRolls(fresh, Stamp(4, 1, 1, 1), item, Ally()));             // an item's spell
    AllyTarget pet = Ally();
    pet.player = false;
    pet.groupMember = false;
    CHECK(!WardRolls(fresh, Stamp(4, 1, 1, 1), Helpful(), pet));           // a pet or a guardian
    AllyTarget charmed = Ally();
    charmed.charmed = true;
    CHECK(!WardRolls(fresh, Stamp(4, 1, 1, 1), Helpful(), charmed));
    AllyTarget hostile = Ally();
    hostile.hostile = true;
    CHECK(!WardRolls(fresh, Stamp(4, 1, 1, 1), Helpful(), hostile));
    AllyTarget dead = Ally();
    dead.alive = false;
    CHECK(!WardRolls(fresh, Stamp(4, 1, 1, 1), Helpful(), dead));
    CHECK(WardRolls(fresh, Stamp(4, 1, 1, 1), Helpful(), Ally()));         // the refusals spent nothing

    // the ward's spell power part
    CHECK(WardAbsorb(69, 1.2338f, 1160) == 69 + 1431);
    CHECK(WardAbsorb(69, 1.2338f, 0) == 69);
    CHECK(WardAbsorb(69, 1.2338f, -50) == 69);          // a negative healing power adds nothing
    CHECK(WardAbsorb(69, 0.0f, 1160) == 69);
}

static void TestFetishRolls()
{
    std::uint32_t constexpr normal = 0x1;               // PROC_HIT_NORMAL
    std::uint32_t constexpr critical = 0x2;             // PROC_HIT_CRITICAL
    CHECK(IsCriticalHit(critical) && IsCriticalHit(critical | 0x400));
    CHECK(!IsCriticalHit(normal) && !IsCriticalHit(0));

    // a crit bleeds; a normal hit never does, and never spends the cast's check
    CastStamp rolled;
    CastStamp const cleave = Stamp(1, 845, 1, 5000);
    CHECK(!FetishRolls(rolled, cleave, Own(), Enemy(), normal));
    CHECK(FetishRolls(rolled, cleave, Own(), Enemy(), critical));
    CHECK(!FetishRolls(rolled, cleave, Own(), Enemy(), critical));          // one bleed per cast
    // a later crit (after the data's internal cooldown) casts the bleed again: the refresh
    CHECK(FetishRolls(rolled, Stamp(1, 845, 2, 11000), Own(), Enemy(), critical));
    CHECK(FetishRolls(rolled, CastStamp{}, Own(), Enemy(), critical));       // a critical auto attack

    // the hit rule's mutations
    CastStamp fresh;
    ProcCast item = Own();
    item.fromItem = true;
    CHECK(!FetishRolls(fresh, Stamp(2, 1, 1, 1), item, Enemy(), critical));
    PayoutTarget calm = Enemy();
    calm.inCombat = false;
    CHECK(!FetishRolls(fresh, Stamp(2, 1, 1, 1), Own(), calm, critical));
    PayoutTarget sheep = Enemy();
    sheep.breakableCrowdControl = true;
    CHECK(!FetishRolls(fresh, Stamp(2, 1, 1, 1), Own(), sheep, critical));
    CHECK(FetishRolls(fresh, Stamp(2, 1, 1, 1), Own(), Enemy(), critical));
}

int main()
{
    TestIds();
    TestIsItemSpell();
    TestEnemyHitRolls();
    TestLidSleepThenRaise();
    TestBelowAThird();
    TestSealSteps();
    TestWardRolls();
    TestFetishRolls();
    return Report("sunken_temple_hard_mode_items_test");
}
