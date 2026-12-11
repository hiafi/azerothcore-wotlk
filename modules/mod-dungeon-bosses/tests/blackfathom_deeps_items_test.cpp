// Host tests for BlackfathomDeepsItemsLogic.h and BlackfathomDeepsItemsCommon.h (the Blackfathom Deeps gear stage,
// BFDG-FX): the ids sit in the `blackfathom_deeps_items` reservation's list slice and clear the hard mode slice, the
// item spell copy pools and the build's `blackfathom_deeps` block; BaseOf / IsItemSpell; the once-per-cast roll taken
// after the filters (a refused first target never spends it); the payout rule (in combat, no breakable crowd control,
// never a player-side unit) and the area enemy rule with the sight from the spot; the ally rule (the wearer or a
// player of its group or raid, alive, never hostile or charmed); the helpful-spell rule (self-only spells, item casts,
// dead or hostile targets); the geyser's most-injured order and the 5-target cap; the melee proc rule; the Puffer's
// refusal, fuse and burst; the Corrode stack rule.
#include "../src/BlackfathomDeeps/BlackfathomDeepsItemsLogic.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>

using namespace BlackfathomDeepsItems;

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

    CastStamp Stamp(void const* spell, std::uint32_t id, std::uint8_t count, std::uint64_t moment)
    {
        return CastStamp{ spell, id, count, moment };
    }

    void TestIds()
    {
        CHECK(kSpellsBlackfathomDeepsItems.first == 218760u && kSpellsBlackfathomDeepsItems.last == 218859u);
        CHECK(kSpellsListEffects.first == 218760u && kSpellsListEffects.last == 218799u);
        CHECK(kSpellsHardModeEffects.first == 218800u && kSpellsHardModeEffects.last == 218829u);
        CHECK(kSpellsListDeclared.first == 218760u && kSpellsListDeclared.last == 218772u);
        CHECK(kCreaturesBlackfathomDeepsItems.first == 301370u && kCreaturesBlackfathomDeepsItems.last == 301374u);
        CHECK(kSpellsListEffects.last < kSpellsHardModeEffects.first);

        std::uint32_t expected = kSpellsListDeclared.first;
        for (std::uint32_t id : { SPELL_GEYSER_STONE, SPELL_GEYSER, SPELL_DARKWATER_TALWAR, SPELL_DARKWATER_SHADOW_BOLT,
                 SPELL_THROW_PUFFERFISH, SPELL_PUFFERFISH_BURST, SPELL_LUCID, SPELL_BITE_OF_SERRAKIS,
                 SPELL_SERRAKIS_POISON, SPELL_STRIKE_OF_THE_HYDRA, SPELL_HYDRA_CORROSIVE_POISON, SPELL_FANG_OF_AKUMAI,
                 SPELL_CORRODE })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsListEffects.Contains(id));
            CHECK(kSpellsBlackfathomDeepsItems.Contains(id));
            CHECK(!kSpellsHardModeEffects.Contains(id));    // the hard mode items (BFDG-HM)
            CHECK(!(id >= 218830u && id <= 218859u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
            CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
            CHECK(!(id >= 218660u && id <= 218759u));       // the Razorfen Kraul gear
            CHECK(id < 220400u);                            // the Razorfen Kraul build's spells start there
            CHECK(id < 221000u);                            // the dungeon build's `blackfathom_deeps` spells
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);                        // a base spell stands for itself
        }
        CHECK(expected == 218773u);
        // not ours: stock spells only (never an id inside a reservation or a copy pool: a spare may be declared later
        // and the write run mints in the pools). 16408, 8313 and 13526 are the stock procs the rebuilt ones replace.
        for (std::uint32_t stock : { 845u, 42842u, 16408u, 8313u, 13526u })
        {
            CHECK(!IsItemSpell(stock));
            CHECK(BaseOf(stock) == 0u);
        }
        // BaseOfIn reads only the slice it is given (the hard mode file passes its own)
        CHECK(BaseOfIn(IdSlice{ 218760, 218760 }, SPELL_GEYSER) == 0u);
        CHECK(BaseOfIn(IdSlice{ 218760, 218760 }, SPELL_GEYSER_STONE) == SPELL_GEYSER_STONE);
    }

    void TestCopies()
    {
        // Whatever the generated header holds (today's, or the one the write run writes), a copy of a list spell
        // resolves to its declared base, and nothing else in the table reads as one of ours.
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
        {
            bool const ours = kSpellsListDeclared.Contains(copy.base);
            CHECK(IsItemSpell(copy.copy) == ours);
            CHECK(BaseOf(copy.copy) == (ours ? copy.base : 0u));
            CHECK(!kSpellsListDeclared.Contains(copy.copy));    // copies mint in the pools, never in the slice
        }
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
        CHECK(!MeleeProcRolls(rolled, Stamp(&cleave, 7, 1, 100), Own(), sheep));
        CHECK(MeleeProcRolls(rolled, Stamp(&cleave, 7, 1, 100), Own(), Enemy()));
        CHECK(!MeleeProcRolls(rolled, Stamp(&cleave, 7, 1, 100), Own(), Enemy()));  // its third: the roll is spent
        // a Chain Heal whose first jump lands on a dead ally still rolls for the next
        int const chain = 0;
        CastStamp healed;
        HelpfulCast dead = Helpful();
        dead.targetAlive = false;
        CHECK(!GeyserStoneRolls(healed, Stamp(&chain, 9, 1, 100), dead));
        CHECK(GeyserStoneRolls(healed, Stamp(&chain, 9, 1, 100), Helpful()));
        CHECK(!GeyserStoneRolls(healed, Stamp(&chain, 9, 1, 100), Helpful()));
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
        AllyTarget wearer;
        wearer.exists = true;
        wearer.alive = true;
        wearer.isWearer = true;
        wearer.player = true;
        CHECK(AllyReaches(wearer));                             // the wearer, grouped or not
        AllyTarget a = GroupMate();
        a.groupMember = false;                                  // a stranger
        CHECK(!AllyReaches(a));
        a = GroupMate();
        a.player = false;                                       // a pet or a guardian: no group member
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
        wearer.charmed = true;                                  // the wearer under a charm
        CHECK(!AllyReaches(wearer));
        a = GroupMate();
        a.exists = false;
        CHECK(!AllyReaches(a));
        CHECK(AreaAllyHolds(GroupMate(), true));
        CHECK(!AreaAllyHolds(GroupMate(), false));
        CHECK(GeyserHolds(GroupMate()) == AllyReaches(GroupMate()));
    }

    void TestHelpfulCast()
    {
        CHECK(IsHelpfulCast(Helpful()));
        HelpfulCast h = Helpful();
        h.selfOnlySpell = true;                                 // a seal, a form, a mount
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.cast.fromItem = true;                                 // a Use, a potion
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.cast.actorIsWearer = false;
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.targetFriendly = false;
        CHECK(!IsHelpfulCast(h));
        h = Helpful();
        h.targetExists = false;
        CHECK(!IsHelpfulCast(h));

        // self-only: every present effect on the caster (1) or none (0)
        std::array<EffectTargets, kMaxSpellEffects> seal{};
        seal[0] = EffectTargets{ true, kTargetUnitCaster, kTargetNone };
        seal[1] = EffectTargets{ true, kTargetUnitCaster, kTargetNone };
        CHECK(IsSelfOnlySpell(seal));
        std::array<EffectTargets, kMaxSpellEffects> flashHeal{};
        flashHeal[0] = EffectTargets{ true, 21, kTargetNone };  // TARGET_UNIT_TARGET_ALLY
        CHECK(!IsSelfOnlySpell(flashHeal));
        std::array<EffectTargets, kMaxSpellEffects> prayer{};
        prayer[0] = EffectTargets{ true, kTargetUnitCaster, kTargetNone };
        prayer[1] = EffectTargets{ true, 20, kTargetNone };     // TARGET_UNIT_CASTER_AREA_PARTY: one effect counts
        CHECK(!IsSelfOnlySpell(prayer));
        std::array<EffectTargets, kMaxSpellEffects> none{};
        CHECK(!IsSelfOnlySpell(none));                          // no effect: not "self-only"
    }

    void TestGeyserOrderAndCap()
    {
        // the most injured first, at most 5 (MaxTargets), a cap of 0 is no cap
        std::array<float, 7> pcts{ 90.0f, 15.0f, 100.0f, 40.0f, 15.5f, 60.0f, 5.0f };
        std::sort(pcts.begin(), pcts.end(), MoreInjured);
        CHECK(pcts[0] == 5.0f && pcts[1] == 15.0f && pcts[2] == 15.5f && pcts[3] == 40.0f && pcts[4] == 60.0f);
        CHECK(!MoreInjured(50.0f, 50.0f));                      // a strict weak order
        CHECK(MoreInjured(10.0f, 20.0f) && !MoreInjured(20.0f, 10.0f));
        CHECK(CappedCount(7, 5) == 5u);
        CHECK(CappedCount(3, 5) == 3u);
        CHECK(CappedCount(5, 5) == 5u);
        CHECK(CappedCount(0, 5) == 0u);
        CHECK(CappedCount(9, 0) == 9u);
    }

    void TestMeleeProc()
    {
        CHECK(MeleeProcCounts(Own(), Enemy()));
        ProcCast c = Own();
        c.fromItem = true;
        CHECK(!MeleeProcCounts(c, Enemy()));
        PayoutTarget t = Enemy();
        t.inCombat = false;
        CHECK(!MeleeProcCounts(Own(), t));
        t = Enemy();
        t.playerSide = true;                                    // a duel
        CHECK(!MeleeProcCounts(Own(), t));
        // each auto attack is its own attempt
        CastStamp rolled;
        CHECK(MeleeProcRolls(rolled, CastStamp{}, Own(), Enemy()));
        CHECK(MeleeProcRolls(rolled, CastStamp{}, Own(), Enemy()));
    }

    void TestCorrodeStacks()
    {
        // each proc adds a stack up to 3 and the engine refreshes the whole duration; the tick is per stack
        std::uint8_t stacks = 0;
        stacks = CorrodeStacksAfterProc(stacks, 3);
        CHECK(stacks == 1);
        stacks = CorrodeStacksAfterProc(stacks, 3);
        CHECK(stacks == 2);
        stacks = CorrodeStacksAfterProc(stacks, 3);
        CHECK(stacks == 3);
        stacks = CorrodeStacksAfterProc(stacks, 3);
        CHECK(stacks == 3);                                     // capped
        CHECK(CorrodeStacksAfterProc(0, 0) == 1);               // no cap column: one stack
        CHECK(CorrodeTick(21, 3) == 63);
        CHECK(CorrodeTick(21, 1) == 21);
        CHECK(CorrodeTick(21, 0) == 0);
    }

    void TestPuffer()
    {
        CHECK(PufferAccepts(Enemy(), false));
        PayoutTarget t = Enemy();
        t.inCombat = false;                                     // never pulls
        CHECK(!PufferAccepts(t, false));
        t = Enemy();
        t.breakableCrowdControl = true;
        CHECK(!PufferAccepts(t, false));
        t = Enemy();
        t.playerSide = true;
        CHECK(!PufferAccepts(t, false));
        t = Enemy();
        t.exists = false;                                       // no target
        CHECK(!PufferAccepts(t, false));
        CHECK(!PufferAccepts(Enemy(), true));                   // Nature-immune: the burst would land on nothing

        // the fuse: the Use's DUMMY amount in seconds; the doc's 2 sec when missing
        CHECK(PufferFuseMs(2) == 2000u);
        CHECK(PufferFuseMs(3) == 3000u);
        CHECK(PufferFuseMs(0) == 2000u);
        CHECK(PufferFuseMs(-1) == 2000u);

        FuseStart const start{ 48, 7 };
        FuseEnd now{ true, true, 48, 7 };
        CHECK(PufferBursts(start, now));
        FuseEnd e = now;
        e.wearerInWorld = false;                                // logged out or teleporting
        CHECK(!PufferBursts(start, e));
        e = now;
        e.wearerAlive = false;
        CHECK(!PufferBursts(start, e));
        e = now;
        e.wearerMapId = 1;                                      // left the dungeon
        CHECK(!PufferBursts(start, e));
        e = now;
        e.wearerInstanceId = 8;                                 // another instance of it
        CHECK(!PufferBursts(start, e));

        // the burst's area: the payout rule and the sight from the spot
        CHECK(PufferBurstHolds(Enemy(), true));
        CHECK(!PufferBurstHolds(Enemy(), false));
        PayoutTarget sheep = Enemy();
        sheep.breakableCrowdControl = true;
        CHECK(!PufferBurstHolds(sheep, true));
        PayoutTarget idle = Enemy();
        idle.inCombat = false;
        CHECK(!PufferBurstHolds(idle, true));
    }
}

int main()
{
    TestIds();
    TestCopies();
    TestOneRollPerCast();
    TestFiltersBeforeTheRoll();
    TestPayoutTarget();
    TestProcCast();
    TestAllyTarget();
    TestHelpfulCast();
    TestGeyserOrderAndCap();
    TestMeleeProc();
    TestCorrodeStacks();
    TestPuffer();
    return Report("blackfathom_deeps_items_test");
}
