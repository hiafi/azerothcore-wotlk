// Host tests for MoltenCoreHardModeItemsLogic.h (the Molten Core gear stage, HM): the declared ids sit in the
// `molten_core_items` reservation's hard mode slice, clear of the list slice and the spare; the hit rule (the wearer's
// own hit on an enemy a payout may reach, the roll taken after the filters, once per cast); the Brand's rune (own
// casts, once per cast, never an item's); the heal rule (Heart, Mantle of the Rising Tide); the Signet's base cooldown
// rule (the larger of the two cooldowns, at the threshold or more, never an item's); the Bracers' threshold and
// lockout; the Cauterizing Ember's health before the heal; the shield's spell power part; the tide's pick (the lowest
// injured ally in range and sight, never the healed one).
#include "../src/MoltenCore/MoltenCoreHardModeItemsLogic.h"
#include "check.h"
#include <array>
#include <cstddef>
#include <cstdint>

using namespace MoltenCoreHardModeItems;

static PayoutTarget Enemy()
{
    PayoutTarget t;
    t.exists = true;
    t.alive = true;
    t.attackable = true;
    t.engaged = true;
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

static HelpfulCast Heal()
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

static TideCandidate Hurt(std::uint32_t health, std::uint32_t maxHealth)
{
    TideCandidate c;
    c.ally = GroupMate();
    c.inRange = true;
    c.inSight = true;
    c.health = health;
    c.maxHealth = maxHealth;
    return c;
}

static void TestIds()
{
    CHECK(kSpellsHardModeDeclared.first == 224680u && kSpellsHardModeDeclared.last == 224712u);
    CHECK(kSpellsHardModeEffects.Contains(kSpellsHardModeDeclared.first));
    CHECK(kSpellsHardModeEffects.Contains(kSpellsHardModeDeclared.last));
    CHECK(!kSpellsListEffects.Contains(kSpellsHardModeDeclared.first));
    CHECK(!kSpellsSpare.Contains(kSpellsHardModeDeclared.last));
    CHECK(SPELL_SPLITTING_BLOW == kSpellsHardModeDeclared.first);
    CHECK(SPELL_CAUTERIZE == kSpellsHardModeDeclared.last);
    CHECK(IsDeclared(SPELL_PURGING_FLAME));
    CHECK(!IsDeclared(224679u));
    CHECK(!IsDeclared(224713u));
    CHECK(SPELL_SPLITTING_BLOW_STRIKE == SPELL_SPLITTING_BLOW + 1);
    CHECK(SPELL_BURNING_RUNE == SPELL_BRAND_OF_THE_SEVEN_RUNES + 1);
    CHECK(SPELL_EMBERS_SPENT == SPELL_SEVEN_EMBERS + 1);
    CHECK(SPELL_WRATH_OF_RAGNAROS == SPELL_WRATH_OF_THE_FIRELORD + 1);
}

static void TestEnemyHit()
{
    int a = 0;
    int b = 0;
    CastStamp rolled;
    CHECK(EnemyHitRolls(rolled, Stamp(&a, 1, 0, 10), Own(), Enemy()));
    CHECK(!EnemyHitRolls(rolled, Stamp(&a, 1, 0, 10), Own(), Enemy()));     // the same cast's second enemy
    CHECK(EnemyHitRolls(rolled, Stamp(&b, 1, 0, 10), Own(), Enemy()));      // a new cast

    // a refused target never spends the cast's roll
    CastStamp fresh;
    PayoutTarget sheeped = Enemy();
    sheeped.breakableCrowdControl = true;
    CHECK(!EnemyHitRolls(fresh, Stamp(&a, 2, 0, 20), Own(), sheeped));
    CHECK(EnemyHitRolls(fresh, Stamp(&a, 2, 0, 20), Own(), Enemy()));

    PayoutTarget idle = Enemy();
    idle.engaged = false;
    CHECK(!EnemyHitRolls(fresh, Stamp(&a, 3, 0, 30), Own(), idle));
    PayoutTarget pet = Enemy();
    pet.playerSide = true;
    CHECK(!EnemyHitRolls(fresh, Stamp(&a, 4, 0, 40), Own(), pet));

    ProcCast item = Own();
    item.fromItem = true;
    CHECK(!EnemyHitRolls(fresh, Stamp(&a, 5, 0, 50), item, Enemy()));
    ProcCast other = Own();
    other.actorIsWearer = false;
    CHECK(!EnemyHitRolls(fresh, Stamp(&a, 6, 0, 60), other, Enemy()));

    // swings carry no spell: every one is its own attempt
    CastStamp swings;
    CHECK(EnemyHitRolls(swings, CastStamp{}, Own(), Enemy()));
    CHECK(EnemyHitRolls(swings, CastStamp{}, Own(), Enemy()));
}

static void TestRune()
{
    int a = 0;
    CastStamp lit;
    CHECK(RuneLights(lit, Stamp(&a, 7, 0, 10), Own()));
    CHECK(!RuneLights(lit, Stamp(&a, 7, 0, 10), Own()));      // one rune a cast
    CHECK(RuneLights(lit, Stamp(&a, 7, 1, 20), Own()));       // the next cast of the same spell
    ProcCast item = Own();
    item.fromItem = true;
    CHECK(!RuneLights(lit, Stamp(&a, 8, 0, 30), item));       // the Use itself, a potion
    ProcCast dead = Own();
    dead.wearerAlive = false;
    CHECK(!RuneLights(lit, Stamp(&a, 9, 0, 40), dead));
}

static void TestHeal()
{
    int a = 0;
    CastStamp rolled;
    CHECK(HealRolls(rolled, Stamp(&a, 1, 0, 10), Heal(), GroupMate()));
    CHECK(!HealRolls(rolled, Stamp(&a, 1, 0, 10), Heal(), GroupMate()));   // a Chain Heal's second ally

    CastStamp fresh;
    AllyTarget pet = GroupMate();
    pet.player = false;
    CHECK(!HealRolls(fresh, Stamp(&a, 2, 0, 20), Heal(), pet));
    AllyTarget stranger = GroupMate();
    stranger.groupMember = false;
    CHECK(!HealRolls(fresh, Stamp(&a, 2, 0, 20), Heal(), stranger));
    AllyTarget self;
    self.exists = true;
    self.alive = true;
    self.isWearer = true;
    CHECK(HealRolls(fresh, Stamp(&a, 2, 0, 20), Heal(), self));

    HelpfulCast selfOnly = Heal();
    selfOnly.selfOnlySpell = true;
    CHECK(!HealRolls(fresh, Stamp(&a, 3, 0, 30), selfOnly, GroupMate()));
    HelpfulCast potion = Heal();
    potion.cast.fromItem = true;
    CHECK(!HealRolls(fresh, Stamp(&a, 4, 0, 40), potion, GroupMate()));
}

static void TestSignet()
{
    CHECK(BaseCooldownMs(180000, 0) == 180000u);
    CHECK(BaseCooldownMs(0, 120000) == 120000u);
    CHECK(BaseCooldownMs(30000, 60000) == 60000u);
    CHECK(LongCooldown(60000, 60));
    CHECK(!LongCooldown(59999, 60));
    CHECK(LongCooldown(600000, 60));
    CHECK(!LongCooldown(0, 60));
    CHECK(!LongCooldown(60000, 0));

    int a = 0;
    CastStamp rolled;
    CHECK(SignetFires(rolled, Stamp(&a, 12472, 0, 10), Own(), 180000, 0, 60));      // a 3 min cooldown
    CHECK(!SignetFires(rolled, Stamp(&a, 12472, 0, 10), Own(), 180000, 0, 60));     // the same cast
    CHECK(!SignetFires(rolled, Stamp(&a, 2, 0, 20), Own(), 30000, 0, 60));          // 30 sec: no
    CHECK(SignetFires(rolled, Stamp(&a, 3, 0, 30), Own(), 0, 120000, 60));          // a category cooldown
    ProcCast item = Own();
    item.fromItem = true;
    CHECK(!SignetFires(rolled, Stamp(&a, 4, 0, 40), item, 120000, 120000, 60));     // an item's Use
}

static void TestEmbers()
{
    CHECK(HealthUnderPct(3499, 10000, 35));
    CHECK(!HealthUnderPct(3500, 10000, 35));
    CHECK(!HealthUnderPct(0, 10000, 0));

    BelowThreshold state;
    state.wearerAlive = true;
    state.belowThreshold = true;
    CHECK(EmbersFire(state));
    state.lockedOut = true;
    CHECK(!EmbersFire(state));
    state.lockedOut = false;
    state.wearerAlive = false;
    CHECK(!EmbersFire(state));
    state.wearerAlive = true;
    state.belowThreshold = false;
    CHECK(!EmbersFire(state));
}

static void TestCauterize()
{
    CHECK(HealthBeforeHeal(5000, 2000) == 3000u);
    CHECK(HealthBeforeHeal(2000, 2000) == 0u);
    CHECK(HealthBeforeHeal(1000, 2500) == 0u);

    int a = 0;
    CastStamp rolled;
    // 3,000 of 10,000 before the heal: under 35%, although 5,000 after it
    CHECK(CauterizeRolls(rolled, Stamp(&a, 1, 0, 10), Heal(), GroupMate(), HealthBeforeHeal(5000, 2000), 10000, 35));
    CHECK(!CauterizeRolls(rolled, Stamp(&a, 1, 0, 10), Heal(), GroupMate(), 3000, 10000, 35));    // the same cast

    CastStamp fresh;
    CHECK(!CauterizeRolls(fresh, Stamp(&a, 2, 0, 20), Heal(), GroupMate(), 3500, 10000, 35));
    CHECK(CauterizeRolls(fresh, Stamp(&a, 2, 0, 20), Heal(), GroupMate(), 3499, 10000, 35));      // after a refusal
    AllyTarget charmed = GroupMate();
    charmed.charmed = true;
    CHECK(!CauterizeRolls(fresh, Stamp(&a, 3, 0, 30), Heal(), charmed, 1000, 10000, 35));
}

static void TestWard()
{
    CHECK(WardAbsorb(1000, 0.5f, 1000) == 1500);
    CHECK(WardAbsorb(1000, 0.5f, 0) == 1000);
    CHECK(WardAbsorb(1000, 0.5f, -50) == 1000);
    CHECK(WardAbsorb(1000, 0.0f, 1000) == 1000);
}

static void TestTide()
{
    std::array<TideCandidate, 4> c{ Hurt(9000, 10000), Hurt(4000, 10000), Hurt(2000, 4000), Hurt(10000, 10000) };
    CHECK(PickTide(c.data(), c.size()) == 1u);                  // 40% beats 50% and 90%; the full one never holds

    c[1].isHealed = true;                                       // never the healed ally
    CHECK(PickTide(c.data(), c.size()) == 2u);
    c[2].inSight = false;
    CHECK(PickTide(c.data(), c.size()) == 0u);
    c[0].inRange = false;
    CHECK(PickTide(c.data(), c.size()) == c.size());            // none: no second heal

    std::array<TideCandidate, 3> d{ Hurt(1000, 10000), Hurt(1000, 10000), Hurt(500, 10000) };
    d[2].ally.alive = false;
    CHECK(PickTide(d.data(), d.size()) == 0u);                  // ties keep the order found; the dead never hold
    d[0].ally.hostile = true;
    CHECK(PickTide(d.data(), d.size()) == 1u);
    CHECK(PickTide(d.data(), 0) == 0u);

    TideCandidate empty = Hurt(0, 0);
    CHECK(!TideHolds(empty));
    CHECK(kRisingTideRadius == 10.0f);
}

int main()
{
    TestIds();
    TestEnemyHit();
    TestRune();
    TestHeal();
    TestSignet();
    TestEmbers();
    TestCauterize();
    TestWard();
    TestTide();
    return Report("molten_core_hard_mode_items_test");
}
