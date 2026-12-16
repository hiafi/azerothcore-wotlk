// Host tests for MaraudonItemsLogic.h and MaraudonItemsCommon.h (the Maraudon gear stage, MARG-FX): the ids sit in
// the `maraudon_items` reservation's list slice and clear the hard mode slice, the item spell copy pools and the
// build's `maraudon` block; the once-per-cast roll taken after the filters (a refused first target never spends it);
// the payout rule (in combat, no breakable crowd control, never a player-side unit) and the area enemy rule with the
// sight from the spot; the item-cast check; the ally rule (the wearer or a player of its group or raid, alive, never
// hostile or charmed); the helpful-spell rule (self-only spells, item casts, dead or hostile targets); the hit proc
// rule and Fist of Stone's helpful roll; Shardling Core's dodge-or-parry check; the Dud Detonator's fuse, the mine's
// life and the deferred blast's place check; the area cap.
#include "../src/Maraudon/MaraudonItemsLogic.h"
#include "check.h"
#include <array>
#include <cstdint>
#include <initializer_list>

using namespace MaraudonItems;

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

static void TestIds()
{
    CHECK(kSpellsMaraudonItems.first == 218940u && kSpellsMaraudonItems.last == 218999u);
    CHECK(kSpellsListEffects.first == 218940u && kSpellsListEffects.last == 218969u);
    CHECK(kSpellsHardModeEffects.first == 218970u && kSpellsHardModeEffects.last == 218989u);
    CHECK(kSpellsListDeclared.first == 218940u && kSpellsListDeclared.last == 218956u);
    CHECK(kCreaturesMaraudonItems.first == 301380u && kCreaturesMaraudonItems.last == 301384u);
    CHECK(kCreaturesListEffects.first == 301380u && kCreaturesListEffects.last == 301380u);
    CHECK(kCreaturesHardModeEffects.first == 301381u && kCreaturesHardModeEffects.last == 301382u);
    CHECK(kSpellsListEffects.last < kSpellsHardModeEffects.first);
    CHECK(kSpellsListEffects.Contains(kSpellsListDeclared.first));
    CHECK(kSpellsListEffects.Contains(kSpellsListDeclared.last));
    std::uint32_t expected = kSpellsListDeclared.first;
    for (std::uint32_t id : { SPELL_DUD_DETONATOR, SPELL_DUD_DETONATOR_DROP, SPELL_DUD_BLAST, SPELL_DUD_BLAST_LOOK,
             SPELL_KEEPERS_LUCID_CHARM, SPELL_SHARDLING_CORE, SPELL_SHARDLING_FLUNG_SHARD, SPELL_SATYRS_LASH,
             SPELL_SATYRS_LASH_SHADOW_BOLT, SPELL_CLAW_OF_CELEBRAS, SPELL_CLAW_POISON, SPELL_GATORBITE_AXE,
             SPELL_GATORBITE_REND, SPELL_FIST_OF_STONE, SPELL_FIST_OF_STONE_ENERGIZE,
             SPELL_PRINCESS_THERADRAS_SCEPTER, SPELL_SCEPTER_WOUND })
    {
        CHECK(id == expected);                          // contiguous, in declaration order
        ++expected;
        CHECK(kSpellsListDeclared.Contains(id));
        CHECK(kSpellsListEffects.Contains(id));
        CHECK(kSpellsMaraudonItems.Contains(id));
        CHECK(IsItemSpell(id));                         // a base id is its own base
        CHECK(BaseOf(id) == id);
        CHECK(!kSpellsHardModeEffects.Contains(id));    // the hard mode items (MARG-HM)
        CHECK(!(id >= 218990u && id <= 218999u));       // the reservation's spare
        CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
        CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
        CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
        CHECK(!(id >= 218860u && id <= 218939u));       // the Razorfen Downs gear
        CHECK(id < 222300u);                            // the dungeon build's `maraudon` spells
    }
    CHECK(expected == 218957u);
    CHECK(NPC_DUD_MINE == kCreaturesListEffects.first);
    CHECK(kCreaturesMaraudonItems.Contains(NPC_DUD_MINE));
    CHECK(!kCreaturesHardModeEffects.Contains(NPC_DUD_MINE));
    // not ours: the stock procs the rebuilt ones replace (G3 A) and other stock spells. A spare id is never probed (it
    // may be declared later and the write run mints in the pools).
    for (std::uint32_t stock : { 18205u, 21952u, 21949u, 21951u, 21961u, 845u, 133u })
    {
        CHECK(!kSpellsMaraudonItems.Contains(stock));
        CHECK(!kSpellsListDeclared.Contains(stock));
        CHECK(!IsItemSpell(stock));
        CHECK(BaseOf(stock) == 0u);
    }
    CHECK(!IsItemSpell(0u));
    // the slice edges (BFDG-R N1: probe outside, never a spare)
    CHECK(!kSpellsMaraudonItems.Contains(218939u));
    CHECK(!kSpellsMaraudonItems.Contains(219000u));
    CHECK(!kCreaturesMaraudonItems.Contains(301379u));
    CHECK(!kCreaturesMaraudonItems.Contains(301385u));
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
    int const blast = 0;
    int const strike = 0;
    ProcCast item = Own();
    item.fromItem = true;
    CHECK(!HitProcRolls(rolled, Stamp(&blast, SPELL_DUD_BLAST, 1, 200), item, Enemy()));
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
    CHECK(!AreaEnemyHolds(Enemy(), false));                 // behind a wall from the mine's spot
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
    CHECK(CharmReaches(GroupMate()));
    AllyTarget self;
    self.exists = true;
    self.alive = true;
    self.isWearer = true;                                   // the wearer, grouped or not
    CHECK(AllyReaches(self));
    CHECK(CharmReaches(self));
    AllyTarget a = GroupMate();
    a.groupMember = false;                                  // a stranger
    CHECK(!AllyReaches(a));
    a = GroupMate();
    a.player = false;                                       // a pet or a guardian: the Charm drops it
    CHECK(!AllyReaches(a));
    CHECK(!CharmReaches(a));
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
    CHECK(!CharmReaches(a));
    self.charmed = true;
    CHECK(!AllyReaches(self));
}

static void TestHelpfulCast()
{
    CHECK(IsHelpfulCast(Helpful()));
    HelpfulCast h = Helpful();
    h.selfOnlySpell = true;                                 // a seal, a form, a mount
    CHECK(!IsHelpfulCast(h));
    h = Helpful();
    h.cast.fromItem = true;                                 // a potion, a Use (the Charm's own heal)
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

static void TestHitProc()
{
    // the wearer's own hit on an enemy a payout may reach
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
    // the Dud Detonator's Arcane Explosion on four enemies rolls once, for its first that passes
    int const arcaneExplosion = 0;
    int rolls = 0;
    PayoutTarget sheep = Enemy();
    sheep.breakableCrowdControl = true;
    if (HitProcRolls(rolled, Stamp(&arcaneExplosion, 1449, 1, 1000), Own(), sheep))
        ++rolls;

    for (int target = 0; target < 3; ++target)
        if (HitProcRolls(rolled, Stamp(&arcaneExplosion, 1449, 1, 1000), Own(), Enemy()))
            ++rolls;

    CHECK(rolls == 1);
}

static void TestHelpfulProc()
{
    // Fist of Stone: a Chain Heal rolls for its first ally that passes; a stranger never spends the roll
    int const chainHeal = 0;
    CastStamp rolled;
    AllyTarget stranger = GroupMate();
    stranger.groupMember = false;
    CHECK(!HelpfulProcRolls(rolled, Stamp(&chainHeal, 1064, 1, 100), Helpful(), stranger));
    CHECK(HelpfulProcRolls(rolled, Stamp(&chainHeal, 1064, 1, 100), Helpful(), GroupMate()));
    CHECK(!HelpfulProcRolls(rolled, Stamp(&chainHeal, 1064, 1, 100), Helpful(), GroupMate()));
    CHECK(HelpfulProcRolls(rolled, Stamp(&chainHeal, 1064, 2, 900), Helpful(), GroupMate()));     // the next cast
    // an item's heal (the Charm's ticks, a potion) and a self-only spell roll nothing
    HelpfulCast item = Helpful();
    item.cast.fromItem = true;
    CHECK(!HelpfulProcRolls(rolled, CastStamp{}, item, GroupMate()));
    HelpfulCast form = Helpful();
    form.selfOnlySpell = true;
    CHECK(!HelpfulProcRolls(rolled, CastStamp{}, form, GroupMate()));
    AllyTarget pet = GroupMate();
    pet.player = false;
    CHECK(!HelpfulProcRolls(rolled, CastStamp{}, Helpful(), pet));
}

static void TestShardFlies()
{
    CHECK(DodgedOrParried(kProcHitDodge));
    CHECK(DodgedOrParried(kProcHitParry));
    CHECK(DodgedOrParried(kProcHitDodge | kProcHitParry));
    CHECK(!DodgedOrParried(0x1u));                          // PROC_HIT_NORMAL
    CHECK(!DodgedOrParried(0x2u));                          // PROC_HIT_CRITICAL
    CHECK(!DodgedOrParried(0x8u));                          // PROC_HIT_MISS
    CHECK(!DodgedOrParried(0x40u));                         // PROC_HIT_BLOCK
    CHECK(!DodgedOrParried(0u));
    CHECK(ShardFlies(true, kProcHitDodge, Enemy()));
    CHECK(ShardFlies(true, kProcHitParry, Enemy()));
    CHECK(!ShardFlies(false, kProcHitDodge, Enemy()));      // a dead wearer
    CHECK(!ShardFlies(true, 0x1u, Enemy()));                // a hit taken
    PayoutTarget duel = Enemy();
    duel.playerSide = true;                                 // a player or a unit a player controls
    CHECK(!ShardFlies(true, kProcHitDodge, duel));
    PayoutTarget sheep = Enemy();
    sheep.breakableCrowdControl = true;
    CHECK(!ShardFlies(true, kProcHitParry, sheep));
}

static void TestFuse()
{
    CHECK(FuseMs(1000) == 1000u);                           // the drop's duration is the fuse
    CHECK(FuseMs(2500) == 2500u);
    CHECK(FuseMs(0) == kMinFuseMs);                         // never a blast inside the drop's own hit
    CHECK(FuseMs(-1) == kMinFuseMs);                        // an endless duration too
    CHECK(kMinFuseMs > 0u);
    CHECK(MineLifeMs(1000) == 2000u);                       // the mine outlives the fuse by its linger
    CHECK(MineLifeMs(FuseMs(0)) > FuseMs(0));
    // the deferred blast belongs where it was set
    Place const set{ 349u, 7u };
    CHECK(StillOn(true, set, Place{ 349u, 7u }));
    CHECK(!StillOn(false, set, Place{ 349u, 7u }));         // logged out
    CHECK(!StillOn(true, set, Place{ 349u, 8u }));          // another Maraudon instance
    CHECK(!StillOn(true, set, Place{ 1u, 0u }));            // left for Kalimdor
}

static void TestCap()
{
    CHECK(CappedCount(3, 5) == 3u);
    CHECK(CappedCount(5, 5) == 5u);
    CHECK(CappedCount(9, 5) == 5u);
    CHECK(CappedCount(9, 0) == 9u);                         // 0 = no cap
    CHECK(CappedCount(0, 5) == 0u);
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
    TestHelpfulProc();
    TestShardFlies();
    TestFuse();
    TestCap();
    return Report("maraudon_items_test");
}
