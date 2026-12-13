// Host tests for RazorfenDownsHardModeItemsLogic.h (the Razorfen Downs gear stage, RFDG-HM): the ids sit in the
// `razorfen_downs_items` reservation's hard mode slice and clear the list slice, the item spell copy pools and the
// build's `razorfen_downs` block; the Greaves's slow cut (which effects, the amount, the Held / Scaled / Fresh reading
// through stacks, refreshes and the casterless rescale, the restore); the Rimeblade's crit rule (filters before its one
// check) and its splash filter; the Shroud's helpful-spell and ally rule (filters before its one roll) and the coat's
// spell power part.
#include "../src/RazorfenDowns/RazorfenDownsHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace RazorfenDownsHardModeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsRazorfenDownsItems.first == 218860u && kSpellsRazorfenDownsItems.last == 218939u);
        CHECK(kSpellsHardModeEffects.first == 218890u && kSpellsHardModeEffects.last == 218914u);
        CHECK(kSpellsHardModeDeclared.first == 218890u && kSpellsHardModeDeclared.last == 218894u);

        std::uint32_t expected = kSpellsHardModeEffects.first;
        for (std::uint32_t id : { SPELL_LONGCLIMB_GREAVES, SPELL_RIMEBLADE_OF_THE_COLDBRINGER,
                 SPELL_RIMEBLADE_FROST_NOVA, SPELL_SHROUD_OF_THE_FROST_SPECTRE, SPELL_RIME_COAT })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardModeEffects.Contains(id));
            CHECK(kSpellsHardModeDeclared.Contains(id));
            CHECK(kSpellsRazorfenDownsItems.Contains(id));
            CHECK(!kSpellsListEffects.Contains(id));        // FX's list effects
            CHECK(!(id >= 218915u && id <= 218939u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
            CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
            CHECK(!(id >= 218760u && id <= 218859u));       // the Blackfathom Deeps gear
            CHECK(id < 221600u);                            // the build's spells start there
        }
        CHECK(expected == 218895u);
        CHECK(!kSpellsHardModeDeclared.Contains(218889u));  // FX's last list id
        CHECK(!kSpellsHardModeDeclared.Contains(218895u));  // the first spare
    }

    // ----------------------------------------------------------------------------------------------------------------

    SlowEffect Slow(std::int32_t amount)
    {
        SlowEffect slow;
        slow.decreaseSpeed = true;
        slow.amount = amount;
        slow.unitAura = true;
        slow.ownedByWearer = true;
        slow.area = false;
        return slow;
    }

    void TestGreavesWhichSlows()
    {
        CHECK(GreavesCut(Slow(-50)));                       // a plain slow on the wearer
        CHECK(GreavesCut(Slow(-1)));

        // the mutations
        SlowEffect slow = Slow(-50);
        slow.decreaseSpeed = false;
        CHECK(!GreavesCut(slow));                           // another aura type
        CHECK(!GreavesCut(Slow(0)));                        // no slow (a disabled effect reads 0)
        CHECK(!GreavesCut(Slow(20)));                       // a positive amount is no slow
        slow = Slow(-50);
        slow.unitAura = false;
        CHECK(!GreavesCut(slow));                           // a dynamic object's ground zone (shared amount)
        slow = Slow(-50);
        slow.ownedByWearer = false;
        CHECK(!GreavesCut(slow));                           // another unit's aura reaching the wearer
        slow = Slow(-50);
        slow.area = true;
        CHECK(!GreavesCut(slow));                           // an area aura (one amount for every unit it reaches)
    }

    void TestGreavesCutAmount()
    {
        CHECK(CutSlowAmount(-50, 30) == -35);               // the doc's example: a 50% slow becomes 35%
        CHECK(CutSlowAmount(-30, 30) == -21);               // ten 3% Deepening Cold stacks: 21% instead of 30%
        CHECK(CutSlowAmount(-3, 30) == -2);                 // one stack, rounded toward no slow
        CHECK(CutSlowAmount(-1, 30) == 0);
        CHECK(CutSlowAmount(-100, 30) == -70);
        CHECK(CutSlowAmount(-70, 30) == -49);
        CHECK(CutSlowAmount(-50, 100) == 0);                // a full cut: no slow
        CHECK(CutSlowAmount(-50, 150) == 0);                // past it: still no slow, never a speed-up
        CHECK(CutSlowAmount(-50, 0) == -50);                // no cut
        CHECK(CutSlowAmount(-50, -10) == -50);              // a negative cut never strengthens a slow
        CHECK(CutSlowAmount(20, 30) == 20);                 // no slow
        CHECK(CutSlowAmount(0, 30) == 0);
        // always weaker or equal, never past zero
        for (std::int32_t amount = -100; amount < 0; ++amount)
        {
            std::int32_t const cut = CutSlowAmount(amount, 30);
            CHECK(cut >= amount && cut <= 0);
        }
    }

    void TestGreavesThroughStacks()
    {
        // A stacking 3% slow (Deepening Cold's shape): the engine's amount is 3 x stacks after each recalculation.
        SlowRecord record;
        CHECK(ReadSlow(record, -3, 1, true) == SlowSeen::Fresh);           // a new slow: no record, cut it
        record = RecordCut(-3, CutSlowAmount(-3, 30), 1);
        CHECK(record.valid && record.uncut == -3 && record.written == -2 && record.stacks == 1);
        CHECK(ReadSlow(record, -2, 1, true) == SlowSeen::Held);            // the cut is in place: nothing to do

        // a second stack: ModStackAmount recalculated it to -6 (the hook runs after it): fresh, cut again
        CHECK(ReadSlow(record, -6, 2, true) == SlowSeen::Fresh);
        record = RecordCut(-6, CutSlowAmount(-6, 30), 2);
        CHECK(record.written == -4);
        CHECK(ReadSlow(record, -4, 2, true) == SlowSeen::Held);

        // ten stacks
        record = RecordCut(-30, CutSlowAmount(-30, 30), 10);
        CHECK(record.written == -21);
        CHECK(ReadSlow(record, -21, 10, true) == SlowSeen::Held);

        // a stack taken off (a dispel of one stack): recalculated to -27 with no hook; the tick sees it fresh
        CHECK(ReadSlow(record, -27, 9, true) == SlowSeen::Fresh);
        // the stack count changed while the recalculated amount happens to equal the written one: still fresh
        CHECK(ReadSlow(record, -21, 7, true) == SlowSeen::Fresh);

        // a refresh at the same stacks: SetStackAmount recalculated it uncut (the hook runs after): fresh
        record = RecordCut(-50, CutSlowAmount(-50, 30), 1);
        CHECK(ReadSlow(record, -50, 1, true) == SlowSeen::Fresh);
        // a duration refresh with no recalculation keeps the cut
        CHECK(ReadSlow(record, -35, 1, true) == SlowSeen::Held);
    }

    void TestGreavesCasterlessRescale()
    {
        // Aura::SetStackAmount without its caster scales the current (cut) amount by new / old stacks: the cut stays,
        // the record follows; cutting it again would cut twice.
        SlowRecord record = RecordCut(-30, -21, 10);
        std::int32_t const scaled = ScaledByStacks(-21, 11, 10);      // -23
        CHECK(scaled == -23);
        CHECK(ReadSlow(record, scaled, 11, false) == SlowSeen::Scaled);
        SlowRecord const next = Rescaled(record, scaled, 11);
        CHECK(next.valid && next.written == -23 && next.uncut == -33 && next.stacks == 11);
        CHECK(ReadSlow(next, -23, 11, false) == SlowSeen::Held);
        // the same rescale with the caster present is a recalculation the engine did not do: it reads fresh
        CHECK(ReadSlow(record, scaled, 11, true) == SlowSeen::Fresh);
        // a casterless amount that is not the rescale (an uncut recalculation): fresh
        CHECK(ReadSlow(record, -33, 11, false) == SlowSeen::Fresh);
        CHECK(ScaledByStacks(-21, 3, 0) == -21);                       // no old stacks: unchanged
    }

    void TestGreavesRestore()
    {
        SlowRecord const record = RecordCut(-50, -35, 1);
        // the cut still in place goes back to the uncut amount
        CHECK(RestoredAmount(record, ReadSlow(record, -35, 1, true), -35, 1) == -50);
        // a recalculated amount is already uncut: left as it is
        CHECK(RestoredAmount(record, ReadSlow(record, -60, 1, true), -60, 1) == -60);
        // a casterless rescale: the rescaled uncut amount
        SlowRecord const stacked = RecordCut(-30, -21, 10);
        std::int32_t const scaled = ScaledByStacks(-21, 5, 10);        // -10
        CHECK(RestoredAmount(stacked, ReadSlow(stacked, scaled, 5, false), scaled, 5) == -15);
        // no record: nothing to restore
        CHECK(RestoredAmount(SlowRecord{}, SlowSeen::Fresh, -40, 1) == -40);
        // cut, then restore: the round trip gives the engine's amount back
        for (std::int32_t amount : { -3, -10, -35, -50, -70, -100 })
        {
            SlowRecord const cut = RecordCut(amount, CutSlowAmount(amount, 30), 2);
            CHECK(RestoredAmount(cut, ReadSlow(cut, cut.written, 2, true), cut.written, 2) == amount);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------

    PayoutTarget Enemy()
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

    ProcCast Own()
    {
        ProcCast cast;
        cast.actorIsWearer = true;
        cast.wearerAlive = true;
        cast.fromItem = false;
        return cast;
    }

    CastStamp Stamp(int tag, std::uint32_t spellId, std::uint8_t count, std::uint64_t moment)
    {
        static int anchors[8];
        return CastStamp{ &anchors[tag], spellId, count, moment };
    }

    void TestRimebladeSetsOff()
    {
        CastStamp rolled;
        CastStamp const fireball = Stamp(0, 133, 1, 1000);
        CHECK(RimebladeSetsOff(rolled, fireball, Own(), true, Enemy()));
        CHECK(!RimebladeSetsOff(rolled, fireball, Own(), true, Enemy()));      // the same cast: one check only
        CHECK(RimebladeSetsOff(rolled, Stamp(0, 133, 2, 2500), Own(), true, Enemy()));   // the next cast checks

        // the filters first: a refused crit never spends the cast's check, a later target of it that passes does
        CastStamp areaRolled;
        CastStamp const arcaneExplosion = Stamp(1, 1449, 1, 5000);
        CHECK(!RimebladeSetsOff(areaRolled, arcaneExplosion, Own(), false, Enemy()));  // no crit on its first target
        PayoutTarget sheeped = Enemy();
        sheeped.breakableCrowdControl = true;
        CHECK(!RimebladeSetsOff(areaRolled, arcaneExplosion, Own(), true, sheeped));  // a sheeped enemy
        PayoutTarget idle = Enemy();
        idle.inCombat = false;
        CHECK(!RimebladeSetsOff(areaRolled, arcaneExplosion, Own(), true, idle));     // not in combat
        CHECK(RimebladeSetsOff(areaRolled, arcaneExplosion, Own(), true, Enemy()));   // the first crit that passes
        CHECK(!RimebladeSetsOff(areaRolled, arcaneExplosion, Own(), true, Enemy()));  // one nova per cast

        // the mutations
        CastStamp fresh;
        ProcCast item = Own();
        item.fromItem = true;
        CHECK(!RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), item, true, Enemy()));     // an item's spell
        ProcCast other = Own();
        other.actorIsWearer = false;
        CHECK(!RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), other, true, Enemy()));    // another unit's spell
        ProcCast dead = Own();
        dead.wearerAlive = false;
        CHECK(!RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), dead, true, Enemy()));
        PayoutTarget player = Enemy();
        player.playerSide = true;
        CHECK(!RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), Own(), true, player));     // a player side unit
        PayoutTarget corpse = Enemy();
        corpse.alive = false;
        CHECK(!RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), Own(), true, corpse));
        PayoutTarget friendly = Enemy();
        friendly.attackable = false;
        CHECK(!RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), Own(), true, friendly));
        CHECK(!RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), Own(), true, PayoutTarget{}));   // no target
        // none of the refused ones spent the check
        CHECK(RimebladeSetsOff(fresh, Stamp(2, 7, 1, 1), Own(), true, Enemy()));
        // an event without a spell has an empty stamp: each is its own attempt
        CastStamp empty;
        CHECK(RimebladeSetsOff(empty, CastStamp{}, Own(), true, Enemy()));
        CHECK(RimebladeSetsOff(empty, CastStamp{}, Own(), true, Enemy()));
    }

    void TestNovaSplash()
    {
        CHECK(NovaSplashHolds(Enemy(), false, true));
        CHECK(!NovaSplashHolds(Enemy(), true, true));                  // the struck enemy takes effect 1 only
        CHECK(!NovaSplashHolds(Enemy(), false, false));                // behind a wall from the struck enemy
        PayoutTarget idle = Enemy();
        idle.inCombat = false;
        CHECK(!NovaSplashHolds(idle, false, true));                    // a mob out of combat: never pulled
        PayoutTarget sheeped = Enemy();
        sheeped.breakableCrowdControl = true;
        CHECK(!NovaSplashHolds(sheeped, false, true));                 // a sheeped mob: never broken
        PayoutTarget pet = Enemy();
        pet.playerSide = true;
        CHECK(!NovaSplashHolds(pet, false, true));                     // a player's pet or a player
        PayoutTarget corpse = Enemy();
        corpse.alive = false;
        CHECK(!NovaSplashHolds(corpse, false, true));
        // the cap: 5 others at most (the spell's MaxTargets), every one below it
        CHECK(CappedCount(8, 5) == 5);
        CHECK(CappedCount(3, 5) == 3);
        CHECK(CappedCount(5, 5) == 5);
    }

    // ----------------------------------------------------------------------------------------------------------------

    HelpfulCast Helpful()
    {
        HelpfulCast helpful;
        helpful.cast = Own();
        helpful.selfOnlySpell = false;
        helpful.targetExists = true;
        helpful.targetAlive = true;
        helpful.targetFriendly = true;
        return helpful;
    }

    AllyTarget Ally()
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

    void TestShroudRolls()
    {
        CastStamp rolled;
        CastStamp const heal = Stamp(3, 2061, 1, 100);
        CHECK(ShroudRolls(rolled, heal, Helpful(), Ally()));
        CHECK(!ShroudRolls(rolled, heal, Helpful(), Ally()));          // the same cast: one roll
        CHECK(ShroudRolls(rolled, Stamp(3, 2061, 2, 1600), Helpful(), Ally()));

        // the wearer itself counts (a Flash Heal on yourself)
        AllyTarget self = Ally();
        self.isWearer = true;
        self.groupMember = false;
        CastStamp selfRolled;
        CHECK(ShroudRolls(selfRolled, Stamp(4, 2061, 1, 1), Helpful(), self));

        // filters first: a Chain Heal whose first target is refused still rolls for a later one
        CastStamp chainRolled;
        CastStamp const chain = Stamp(5, 1064, 1, 9000);
        AllyTarget stranger = Ally();
        stranger.groupMember = false;
        CHECK(!ShroudRolls(chainRolled, chain, Helpful(), stranger));  // a player outside the group
        CHECK(ShroudRolls(chainRolled, chain, Helpful(), Ally()));
        CHECK(!ShroudRolls(chainRolled, chain, Helpful(), Ally()));

        // the mutations
        CastStamp fresh;
        HelpfulCast selfOnly = Helpful();
        selfOnly.selfOnlySpell = true;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), selfOnly, Ally()));       // a seal, a form, a mount
        HelpfulCast item = Helpful();
        item.cast.fromItem = true;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), item, Ally()));           // an item's spell
        HelpfulCast other = Helpful();
        other.cast.actorIsWearer = false;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), other, Ally()));          // another healer's spell
        HelpfulCast onEnemy = Helpful();
        onEnemy.targetFriendly = false;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), onEnemy, Ally()));
        AllyTarget pet = Ally();
        pet.player = false;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), pet));         // a pet or a guardian
        AllyTarget charmed = Ally();
        charmed.charmed = true;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), charmed));     // a mind-controlled player
        AllyTarget hostile = Ally();
        hostile.hostile = true;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), hostile));
        AllyTarget dead = Ally();
        dead.alive = false;
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), dead));
        CHECK(!ShroudRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), AllyTarget{}));
        // none of the refused ones spent the roll
        CHECK(ShroudRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), Ally()));
    }

    void TestCoatAbsorb()
    {
        // the data's base line plus coefficient x healing power (spell power potency 36 resolves to about 131 + 1.0094
        // x spell power at level 60: about 1,302 at 1,160)
        CHECK(CoatAbsorb(131, 1.0094f, 1160) == 131 + 1170);
        CHECK(CoatAbsorb(131, 1.0094f, 0) == 131);                     // no healing power: the base line
        CHECK(CoatAbsorb(131, 1.0094f, -50) == 131);                   // a negative one adds nothing
        CHECK(CoatAbsorb(131, 0.0f, 1160) == 131);                     // no coefficient: the base line
        CHECK(CoatAbsorb(131, 1.0094f, 2000) > CoatAbsorb(131, 1.0094f, 1000));   // grows with healing power
    }
}

int main()
{
    TestIds();
    TestGreavesWhichSlows();
    TestGreavesCutAmount();
    TestGreavesThroughStacks();
    TestGreavesCasterlessRescale();
    TestGreavesRestore();
    TestRimebladeSetsOff();
    TestNovaSplash();
    TestShroudRolls();
    TestCoatAbsorb();
    return Report("razorfen_downs_hard_mode_items_test");
}
