// Host tests for MoltenCoreListItemsLogic.h and MoltenCoreItemsCommon.h (the Molten Core gear stage, FX): the ids sit
// in the `molten_core_items` reservation's list slice and clear the hard mode slice, the spare, the item spell copy
// pools and the raid build's planned `molten_core` block; the once-per-cast roll taken after the filters; the payout
// rule (engaged with the wearer or its group, no breakable crowd control, never a player-side unit); the item-cast
// check; the ally and helpful-spell rules; Lifted Doom's charge (one per cast, its heal rule) and its dispel pick (a
// curse first, else the first magic effect); the area pick Earthshaker and Thunderstrike use (the enemy hit first when
// the list holds it, as Earthshaker's area does; Thunderstrike's chain list holds only the jumps; then the nearest that
// hold, the cap); the per-wearer cap; the deferred payout's place check.
#include "../src/MoltenCore/MoltenCoreListItemsLogic.h"
#include "check.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

using namespace MoltenCoreListItems;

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

static AreaCandidate Candidate(float distanceSq, bool primary = false)
{
    AreaCandidate c;
    c.state = Enemy();
    c.primary = primary;
    c.inSight = true;
    c.distanceSq = distanceSq;
    return c;
}

static void TestIds()
{
    CHECK(kSpellsMoltenCoreItems.first == 224600u && kSpellsMoltenCoreItems.last == 224799u);
    CHECK(kSpellsListEffects.first == 224600u && kSpellsListEffects.last == 224679u);
    CHECK(kSpellsHardModeEffects.first == 224680u && kSpellsHardModeEffects.last == 224759u);
    CHECK(kSpellsSpare.first == 224760u && kSpellsSpare.last == 224799u);
    CHECK(kSpellsListDeclared.first == 224600u && kSpellsListDeclared.last == 224635u);
    CHECK(kCreaturesMoltenCoreItems.first == 302240u && kCreaturesMoltenCoreItems.last == 302249u);
    CHECK(kCreaturesListEffects.first == 302240u && kCreaturesListEffects.last == 302241u);
    CHECK(kCreaturesHardModeEffects.first == 302242u && kCreaturesHardModeEffects.last == 302246u);
    CHECK(kSpellsListEffects.last + 1 == kSpellsHardModeEffects.first);     // the slices tile the reservation
    CHECK(kSpellsHardModeEffects.last + 1 == kSpellsSpare.first);
    CHECK(kSpellsSpare.last == kSpellsMoltenCoreItems.last);
    CHECK(kSpellsMoltenCoreItems.last < 224800u);       // the raid build's planned `molten_core` spells
    CHECK(kCreaturesMoltenCoreItems.last < 302250u);    // ... and creatures
    std::uint32_t expected = kSpellsListDeclared.first;
    for (std::uint32_t id : { SPELL_LUCIFRONS_LIFTED_DOOM, SPELL_LIFTED_DOOM_HEAL, SPELL_FRENZIED_HOUNDS_FANG,
             SPELL_FRENZY, SPELL_EARTHSHAKER, SPELL_EARTHSHAKER_STUN, SPELL_ESKHANDARS_RIGHT_CLAW,
             SPELL_ESKHANDARS_RAGE, SPELL_RING_OF_SPELL_POWER, SPELL_MOLTEN_INSIGHT, SPELL_GUTGORE_RIPPER,
             SPELL_GUTGORE_SHADOW_BOLT, SPELL_DRILLBORER_DISK, SPELL_DRILLBORER_THORNS, SPELL_SHAZZRAHS_GATE_SHARD,
             SPELL_ARCANE_BURST, SPELL_SHARD_OF_THE_FLAME, SPELL_FLAME_RESOLVE, SPELL_EPHEMERAL_POWER,
             SPELL_SHADOWSTRIKE, SPELL_SHADOWSTRIKE_DRAIN_LIFE, SPELL_SUMMON_THUNDERSTRIKE, SPELL_THUNDERSTRIKE,
             SPELL_THUNDERSTRIKE_CHAIN_LIGHTNING, SPELL_SUMMON_SHADOWSTRIKE, SPELL_BURNING_CHAIN,
             SPELL_CAUTERIZING_BAND, SPELL_CAUTERIZE, SPELL_ESSENCE_OF_THE_PURE_FLAME, SPELL_FIERY_AURA,
             SPELL_PERDITIONS_BLADE, SPELL_PERDITIONS_FIREBOLT, SPELL_SPINAL_REAPER, SPELL_SPINAL_REAPER_RESTORE,
             SPELL_BONEREAVERS_EDGE, SPELL_BONEREAVERS_EDGE_BUFF })
    {
        CHECK(id == expected);                          // contiguous, in declaration order
        ++expected;
        CHECK(kSpellsListDeclared.Contains(id));
        CHECK(kSpellsListEffects.Contains(id));
        CHECK(kSpellsMoltenCoreItems.Contains(id));
        CHECK(IsItemSpell(id));                         // a base id is its own base
        CHECK(BaseOf(id) == id);
        CHECK(!kSpellsHardModeEffects.Contains(id));    // the hard mode items (HM)
        CHECK(!kSpellsSpare.Contains(id));              // the orchestrator's spare
        CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
        CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
        CHECK(!(id >= 220000u && id <= 220399u));       // ... its third (item_copies_2)
        CHECK(!(id >= 223200u && id <= 223599u));       // ... and its fourth (item_copies_3)
    }
    CHECK(expected == 224636u);
    // not ours: the stock spells the rebuilt effects replace (G19). A spare id is never probed.
    for (std::uint32_t stock : { 21151u, 21152u, 21153u, 21170u, 21179u, 21180u, 21181u, 21185u, 21186u, 22640u,
             23210u, 23266u, 23267u, 23271u, 15438u, 18050u })
    {
        CHECK(!kSpellsMoltenCoreItems.Contains(stock));
        CHECK(!IsItemSpell(stock));
        CHECK(BaseOf(stock) == 0u);
    }
    CHECK(!IsItemSpell(0u));
    CHECK(!kSpellsMoltenCoreItems.Contains(224599u));   // the slice edges (probe outside, never a spare)
    CHECK(!kSpellsMoltenCoreItems.Contains(224800u));
}

static void TestOneRollPerCast()
{
    int const a = 0;
    int const b = 0;
    CastStamp rolled;
    CHECK(TakeRoll(rolled, Stamp(&a, 100u, 1u, 5000u)));
    CHECK(!TakeRoll(rolled, Stamp(&a, 100u, 1u, 5000u)));   // the same cast's next target
    CHECK(TakeRoll(rolled, Stamp(&a, 100u, 2u, 5000u)));    // the next cast of the same spell
    CHECK(TakeRoll(rolled, Stamp(&b, 100u, 2u, 5000u)));    // another Spell object
    CHECK(TakeRoll(rolled, Stamp(&b, 100u, 2u, 6000u)));    // the address reused later
    CHECK(TakeRoll(rolled, CastStamp{}));                   // an auto attack: every swing its own attempt
    CHECK(TakeRoll(rolled, CastStamp{}));
    CHECK(CastMoment(0u, 7000u) == 7000u);
    CHECK(CastMoment(4000u, 7000u) == 4000u);               // a delayed spell keeps its launch moment
}

static void TestPayoutTarget()
{
    CHECK(PayoutReaches(Enemy()));
    PayoutTarget t = Enemy();
    t.engaged = false;                                      // never pulls
    CHECK(!PayoutReaches(t));
    t = Enemy();
    t.breakableCrowdControl = true;
    CHECK(!PayoutReaches(t));
    t = Enemy();
    t.playerSide = true;                                    // a player, a pet, a charmed unit
    CHECK(!PayoutReaches(t));
    t = Enemy();
    t.alive = false;
    CHECK(!PayoutReaches(t));
    t = Enemy();
    t.attackable = false;
    CHECK(!PayoutReaches(t));
    CHECK(!PayoutReaches(PayoutTarget{}));
    CHECK(AreaEnemyHolds(Enemy(), true));
    CHECK(!AreaEnemyHolds(Enemy(), false));
}

static void TestProcCast()
{
    CHECK(WearersOwnCast(Own()));
    ProcCast c = Own();
    c.fromItem = true;                                      // a Use, a potion
    CHECK(!WearersOwnCast(c));
    c = Own();
    c.actorIsWearer = false;
    CHECK(!WearersOwnCast(c));
    c = Own();
    c.wearerAlive = false;
    CHECK(!WearersOwnCast(c));
}

static void TestAllyTarget()
{
    CHECK(AllyReaches(GroupMate()));
    AllyTarget a = GroupMate();
    a.groupMember = false;
    CHECK(!AllyReaches(a));
    a = GroupMate();
    a.player = false;                                       // a pet is no group member
    CHECK(!AllyReaches(a));
    a = AllyTarget{};
    a.exists = true;
    a.alive = true;
    a.isWearer = true;
    CHECK(AllyReaches(a));
    a.charmed = true;
    CHECK(!AllyReaches(a));
    a = GroupMate();
    a.hostile = true;
    CHECK(!AllyReaches(a));
}

static void TestHelpfulCast()
{
    CHECK(IsHelpfulCast(Heal()));
    HelpfulCast h = Heal();
    h.selfOnlySpell = true;
    CHECK(!IsHelpfulCast(h));
    h = Heal();
    h.targetFriendly = false;
    CHECK(!IsHelpfulCast(h));
    h = Heal();
    h.targetAlive = false;
    CHECK(!IsHelpfulCast(h));
    h = Heal();
    h.cast.fromItem = true;
    CHECK(!IsHelpfulCast(h));

    std::array<EffectTargets, kMaxSpellEffects> self{};
    self[0] = EffectTargets{ true, kTargetUnitCaster, kTargetNone };
    CHECK(IsSelfOnlySpell(self));
    std::array<EffectTargets, kMaxSpellEffects> other = self;
    other[1] = EffectTargets{ true, 21u, kTargetNone };     // TARGET_UNIT_TARGET_ALLY
    CHECK(!IsSelfOnlySpell(other));
    CHECK(!IsSelfOnlySpell(std::array<EffectTargets, kMaxSpellEffects>{}));
}

// Lucifron's Lifted Doom: one charge per cast, after the heal rule; a refused unit never spends the cast's charge.
static void TestLiftedDoomCharge()
{
    int const chainHeal = 0;
    CastStamp rolled;
    CHECK(HealSpendsCharge(rolled, Stamp(&chainHeal, 1064u, 1u, 100u), Heal()));
    CHECK(!HealSpendsCharge(rolled, Stamp(&chainHeal, 1064u, 1u, 100u), Heal()));     // its second unit
    CHECK(HealSpendsCharge(rolled, Stamp(&chainHeal, 1064u, 2u, 3000u), Heal()));     // the next cast

    CastStamp fresh;
    HelpfulCast dead = Heal();
    dead.targetAlive = false;
    CHECK(!HealSpendsCharge(fresh, Stamp(&chainHeal, 1064u, 3u, 5000u), dead));       // refused: no charge
    CHECK(HealSpendsCharge(fresh, Stamp(&chainHeal, 1064u, 3u, 5000u), Heal()));      // the same cast's next unit
    HelpfulCast fromItem = Heal();
    fromItem.cast.fromItem = true;                                                    // a healing potion
    CHECK(!HealSpendsCharge(fresh, Stamp(&chainHeal, 2024u, 1u, 9000u), fromItem));
}

// The dispel pick: a curse first wherever it sits, else the first magic effect, else none.
static void TestDispelPick()
{
    std::array<DispelKind, 4> const curseLast{ DispelKind::Magic, DispelKind::Other, DispelKind::Magic,
        DispelKind::Curse };
    CHECK(PickDispel(curseLast.data(), curseLast.size()) == 3u);
    std::array<DispelKind, 3> const magicOnly{ DispelKind::Other, DispelKind::Magic, DispelKind::Magic };
    CHECK(PickDispel(magicOnly.data(), magicOnly.size()) == 1u);
    std::array<DispelKind, 3> const twoCurses{ DispelKind::Curse, DispelKind::Magic, DispelKind::Curse };
    CHECK(PickDispel(twoCurses.data(), twoCurses.size()) == 0u);
    std::array<DispelKind, 2> const neither{ DispelKind::Other, DispelKind::Other };
    CHECK(PickDispel(neither.data(), neither.size()) == 2u);
    CHECK(PickDispel(nullptr, 0u) == 0u);
}

// The area pick (Earthshaker's 5, Thunderstrike's 3; HM's areas): the primary first when it holds, then the nearest
// that hold, the cap in all; a refused enemy (not engaged, crowd-controlled, player side, out of sight) never counts.
static void TestAreaPick()
{
    std::array<std::size_t, kMaxAreaPick> picked{};
    std::array<AreaCandidate, 7> c{ Candidate(9.0f), Candidate(0.0f, true), Candidate(4.0f), Candidate(1.0f),
        Candidate(16.0f), Candidate(2.0f), Candidate(3.0f) };
    c[5].state.breakableCrowdControl = true;            // a sheep
    c[6].inSight = false;                               // behind a pillar
    CHECK(PickArea(c.data(), c.size(), 5u, picked) == 5u);
    CHECK(picked[0] == 1u);                             // the enemy hit
    CHECK(picked[1] == 3u);                             // then the nearest that hold
    CHECK(picked[2] == 2u);
    CHECK(picked[3] == 0u);
    CHECK(picked[4] == 4u);

    CHECK(PickArea(c.data(), c.size(), 3u, picked) == 3u);     // Thunderstrike's chain: 3 in all
    CHECK(picked[0] == 1u && picked[1] == 3u && picked[2] == 2u);

    c[0].state.playerSide = true;                       // a mind-controlled player
    c[2].state.engaged = false;                         // an idle pack nearby
    c[4].state.alive = false;
    CHECK(PickArea(c.data(), c.size(), 5u, picked) == 2u);
    CHECK(picked[0] == 1u && picked[1] == 3u);

    c[1].state.breakableCrowdControl = true;            // the primary under a crowd control: the others still count
    CHECK(PickArea(c.data(), c.size(), 5u, picked) == 1u);
    CHECK(picked[0] == 3u);

    CHECK(PickArea(c.data(), c.size(), 0u, picked) == 0u);
    CHECK(PickArea(nullptr, 0u, 5u, picked) == 0u);
    std::array<AreaCandidate, kMaxAreaPick + 4> many{};
    for (std::size_t i = 0; i < many.size(); ++i)
        many[i] = Candidate(static_cast<float>(i));

    CHECK(PickArea(many.data(), many.size(), 40u, picked) == kMaxAreaPick);   // never past the buffer
}

static void TestWearerCap()
{
    CHECK(UnderWearerCap(0u, 1u));
    CHECK(!UnderWearerCap(1u, 1u));
    CHECK(UnderWearerCap(4u, 5u));
    CHECK(!UnderWearerCap(5u, 5u));
    CHECK(!UnderWearerCap(0u, 0u));
}

static void TestPlace()
{
    Place const set{ 409u, 7u };
    CHECK(StillOn(true, set, Place{ 409u, 7u }));
    CHECK(!StillOn(false, set, Place{ 409u, 7u }));         // logged out
    CHECK(!StillOn(true, set, Place{ 409u, 8u }));          // another Molten Core
    CHECK(!StillOn(true, set, Place{ 0u, 0u }));            // hearthed out
}

int main()
{
    TestIds();
    TestOneRollPerCast();
    TestPayoutTarget();
    TestProcCast();
    TestAllyTarget();
    TestHelpfulCast();
    TestLiftedDoomCharge();
    TestDispelPick();
    TestAreaPick();
    TestWearerCap();
    TestPlace();
    return Report("molten_core_list_items_test");
}
