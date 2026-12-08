// Host tests for DireMaulHardModeItemsLogic.h (the Dire Maul gear stage, DMG-HM1 and DMG-HM2): the ids sit in the
// `dire_maul_items` reservation's HM-1 and HM-2 slices and clear the list and set slices, the item spell copy ranges
// and the build's `dire_maul` block; IsItemSpell / BaseOf / TierIdsOf; the once-per-cast stamp; the payout rule and
// the vine's jump pick and stay rule; the heal picks (the Seed's bloom and cap, the Cuffs' copy) and the Seed's bloom
// ticks; the wolf look's show and undo rule; the spread arithmetic of Link of the Binding Chain; the eye's growth and
// total; the Cuffs' cast rule and cooldown. DMG-HM2: the Gavel's interrupt stamp and credit, the Chain of Da Court's
// five-hit counter, the Pauldrons' 30% crossing and lockout.
#include "../src/DireMaul/DireMaulHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <vector>

using namespace DireMaulHardModeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsDireMaulItems.first == 217040u && kSpellsDireMaulItems.last == 217159u);
        CHECK(kSpellsHardModeHm1.first == 217090u && kSpellsHardModeHm1.last == 217119u);
        CHECK(kSpellsHardModeHm2.first == 217120u && kSpellsHardModeHm2.last == 217139u);
        CHECK(kCreaturesDireMaulItems.first == 301355u && kCreaturesDireMaulItems.last == 301359u);

        std::uint32_t expected = kSpellsHardModeHm1.first;
        for (std::uint32_t id : { SPELL_FEL_RIPE_SEED, SPELL_FEL_RIPE_BLOOM, SPELL_WILDSHAPERS_HIDE,
                 SPELL_WILDSHAPERS_SHAPE, SPELL_FELVINE_SCYTHE, SPELL_FELVINE, SPELL_LINK_OF_THE_BINDING_CHAIN,
                 SPELL_BINDING_CHAIN, SPELL_EYE_OF_IMMOLTHAR, SPELL_GAZE_OF_IMMOLTHAR, SPELL_GAZE_OF_IMMOLTHAR_HIT,
                 SPELL_SUMMONERS_SEVERED_CUFFS })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardModeHm1.Contains(id));
            CHECK(kSpellsDireMaulItems.Contains(id));
            CHECK(!kSpellsHardModeHm2.Contains(id));
            CHECK(!(id >= 217040u && id <= 217089u));       // FX-1's list effects and SETS' set bonuses
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... and its second range
            CHECK(id < 217160u);                            // the dungeon build's `dire_maul` spells start there
            CHECK(IsDeclared(id));
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);                        // a base spell stands for itself
        }
        CHECK(expected == 217102u);
        CHECK(!IsDeclared(217089u) && !IsDeclared(217102u) && !IsDeclared(217119u));  // 217120 on: HM-2
        CHECK(!IsItemSpell(217040u));                       // a list effect is not a hard mode item spell

        CHECK(kCreaturesDireMaulItems.Contains(NPC_FEL_RIPE_SEED));
        CHECK(NPC_FEL_RIPE_SEED == 301356u);
        CHECK(NPC_FEL_RIPE_SEED != 301355u);                // FX-1's Pimgib's imp
        CHECK(!(NPC_FEL_RIPE_SEED >= 301350u && NPC_FEL_RIPE_SEED <= 301354u));  // the Stockade gear's helpers
        CHECK(NPC_FEL_RIPE_SEED < 301620u);                 // the build's creatures start there

        // DMG-HM2: King Gordok's seven, contiguous from the slice's start.
        expected = kSpellsHardModeHm2.first;
        for (std::uint32_t id : { SPELL_CHORUSHS_GAVEL, SPELL_ORDER_IN_DA_COURT, SPELL_CHAIN_OF_DA_COURT,
                 SPELL_CHAIN_LASH, SPELL_KINGSLAYERS_PAULDRONS, SPELL_KINGSLAYERS_DEFIANCE, SPELL_DEFIANCE_SPENT })
        {
            CHECK(id == expected);
            ++expected;
            CHECK(kSpellsHardModeHm2.Contains(id));
            CHECK(kSpellsDireMaulItems.Contains(id));
            CHECK(!kSpellsHardModeHm1.Contains(id));
            CHECK(!(id >= 205410u && id <= 205599u));
            CHECK(!(id >= 219000u && id <= 219399u));
            CHECK(id < 217160u);
            CHECK(IsDeclared(id));
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);
        }
        CHECK(expected == 217127u);
        CHECK(!IsDeclared(217119u) && !IsDeclared(217127u) && !IsDeclared(217139u) && !IsDeclared(217140u));
        CHECK(std::size(kDeclaredSlices) == 2);
    }

    void TestTierIds()
    {
        std::uint32_t ids[kMaxTiers] = {};
        std::size_t const count = TierIdsOf(SPELL_FELVINE, ids, kMaxTiers);
        CHECK(count >= 1 && count <= kMaxTiers);
        CHECK(ids[0] == SPELL_FELVINE);                     // the base first
        for (std::size_t i = 1; i < count; ++i)
        {
            CHECK(ids[i] != SPELL_FELVINE);
            CHECK(BaseOf(ids[i]) == SPELL_FELVINE);         // every copy stands for the base
            CHECK(IsItemSpell(ids[i]));
        }

        std::uint32_t one[1] = {};
        CHECK(TierIdsOf(SPELL_GAZE_OF_IMMOLTHAR, one, 1) == 1);  // the cap holds
        CHECK(one[0] == SPELL_GAZE_OF_IMMOLTHAR);
        CHECK(TierIdsOf(SPELL_BINDING_CHAIN, ids, 0) == 0);

        // The unscaled effects resolve to themselves on every tier.
        CHECK(ItemSpellCopies::Resolve(SPELL_LINK_OF_THE_BINDING_CHAIN, SPELL_BINDING_CHAIN) == SPELL_BINDING_CHAIN);
        CHECK(ItemSpellCopies::Resolve(SPELL_FEL_RIPE_SEED, SPELL_FEL_RIPE_BLOOM) == SPELL_FEL_RIPE_BLOOM);
    }

    void TestOneRollPerCast()
    {
        int spellA = 0;
        int spellB = 0;
        CastStamp rolled;
        CastStamp const first{ &spellA, SPELL_FELVINE, 3, CastMoment(0, 1000) };
        CHECK(!SameCast(rolled, first));                    // nothing rolled yet
        rolled = first;
        CHECK(SameCast(rolled, first));                     // the same cast's next target: no roll
        CastStamp const nextCast{ &spellA, SPELL_FELVINE, 4, CastMoment(0, 1000) };
        CHECK(!SameCast(rolled, nextCast));                 // a new cast count
        CastStamp const later{ &spellA, SPELL_FELVINE, 3, CastMoment(0, 1100) };
        CHECK(!SameCast(rolled, later));                    // a later update
        CastStamp const other{ &spellB, SPELL_FELVINE, 3, CastMoment(0, 1000) };
        CHECK(!SameCast(rolled, other));                    // another Spell object
        CastStamp const swing{ nullptr, 0, 0, 1000 };
        CHECK(!SameCast(CastStamp{}, swing));               // an auto attack is always its own attempt
        CHECK(!SameCast(swing, swing));

        // A traveling spell keeps its launch moment for every target it reaches later.
        CastStamp const launched{ &spellA, SPELL_FELVINE, 5, CastMoment(900, 1000) };
        CastStamp const landed{ &spellA, SPELL_FELVINE, 5, CastMoment(900, 1400) };
        CHECK(SameCast(launched, landed));
        CHECK(CastMoment(0, 1234) == 1234u);
    }

    PayoutTarget ValidVictim()
    {
        PayoutTarget t;
        t.alive = true;
        t.attackable = true;
        t.inCombat = true;
        return t;
    }

    void TestPayoutTarget()
    {
        CHECK(PayoutReaches(ValidVictim()));
        CHECK(!PayoutReaches(PayoutTarget{}));

        PayoutTarget t = ValidVictim();
        t.alive = false;
        CHECK(!PayoutReaches(t));
        t = ValidVictim();
        t.attackable = false;
        CHECK(!PayoutReaches(t));
        t = ValidVictim();
        t.inCombat = false;
        CHECK(!PayoutReaches(t));                           // a bonus never pulls
        t = ValidVictim();
        t.breakableCrowdControl = true;
        CHECK(!PayoutReaches(t));
        t = ValidVictim();
        t.playerSide = true;
        CHECK(!PayoutReaches(t));                           // PvE only
        t = ValidVictim();
        t.alreadyMarked = true;
        CHECK(!PayoutReaches(t));                           // one vine, one eye per target per wearer
    }

    EnemyCandidate Enemy(float distance)
    {
        EnemyCandidate e;
        e.distance = distance;
        e.alive = true;
        e.attackable = true;
        e.engaged = true;
        e.inSight = true;
        return e;
    }

    void TestVineJump()
    {
        CHECK(VineJumps(true, true, true, 6000, 2000));
        CHECK(VineJumps(true, true, true, 2000, 2000));     // exactly one tick left
        CHECK(!VineJumps(true, true, true, 1999, 2000));    // less than a tick: it would deal nothing
        CHECK(!VineJumps(false, true, true, 6000, 2000));   // ran out, dispelled or left: no jump
        CHECK(!VineJumps(true, false, true, 6000, 2000));   // a dead wearer
        CHECK(!VineJumps(true, true, false, 6000, 2000));   // another map
        CHECK(!VineJumps(true, true, true, 6000, 0));

        float const radius = 8.0f;
        std::vector<EnemyCandidate> enemies{ Enemy(5.0f), Enemy(2.0f), Enemy(3.0f) };
        CHECK(NearestEligible(enemies, radius) == 1);
        enemies[1].alreadyMarked = true;                    // carries the wearer's vine already
        CHECK(NearestEligible(enemies, radius) == 2);
        enemies[2].inSight = false;                         // behind a wall from the corpse
        CHECK(NearestEligible(enemies, radius) == 0);
        enemies[0].engaged = false;                         // not fighting the wearer or the group
        CHECK(NearestEligible(enemies, radius) == -1);

        std::vector<EnemyCandidate> far{ Enemy(8.5f), Enemy(8.0f) };
        CHECK(NearestEligible(far, radius) == 1);           // the edge counts
        far[1].playerSide = true;
        CHECK(NearestEligible(far, radius) == -1);
        std::vector<EnemyCandidate> cc{ Enemy(1.0f), Enemy(4.0f) };
        cc[0].breakableCrowdControl = true;
        CHECK(NearestEligible(cc, radius) == 1);
        std::vector<EnemyCandidate> tie{ Enemy(3.0f), Enemy(3.0f) };
        CHECK(NearestEligible(tie, radius) == 0);           // ties keep the search's order
        CHECK(NearestEligible({}, radius) == -1);
    }

    void TestHealPicks()
    {
        CHECK(IsInjured(50, 100));
        CHECK(!IsInjured(100, 100));
        CHECK(!IsInjured(0, 100));                          // the dead are no heal target
        CHECK(LowerHealthFraction(30, 100, 400, 1000));     // 30% below 40%
        CHECK(!LowerHealthFraction(40, 100, 400, 1000));    // equal: not lower

        std::vector<Ally> group{
            { 1, 900, 1000 },   // 90%
            { 2, 200, 1000 },   // 20%
            { 3, 1000, 1000 },  // full: never picked
            { 4, 50, 100 },     // 50%
            { 5, 300, 1000 },   // 30%
            { 6, 600, 1000 },   // 60%
            { 7, 700, 1000 },   // 70%
            { 8, 0, 1000 },     // dead
        };
        std::vector<Ally> const picked = MostInjured(group, 5);
        CHECK(picked.size() == 5);                          // the Seed's cap
        CHECK(picked.size() == 5 && picked[0].id == 2 && picked[1].id == 5 && picked[2].id == 4
            && picked[3].id == 6 && picked[4].id == 7);
        CHECK(MostInjured(group, 0).empty());
        CHECK(MostInjured(group, -1).empty());
        CHECK(MostInjured(group, 50).size() == 6);          // every injured one, no more

        std::vector<Ally> const same{ { 10, 50, 100 }, { 11, 500, 1000 } };
        std::vector<Ally> const stable = MostInjured(same, 2);
        CHECK(stable.size() == 2 && stable[0].id == 10 && stable[1].id == 11);  // stable at the same fraction

        CHECK(CuffsPick(group) == 2);
        CHECK(CuffsPick({ { 3, 1000, 1000 } }) == 0);       // nobody injured
        CHECK(CuffsPick({}) == 0);
    }

    void TestSeed()
    {
        // 4 sec of growing, then 8 sec of bloom: ticks 5 to 12 heal.
        for (std::uint32_t tick = 0; tick <= 4; ++tick)
            CHECK(!SeedHeals(tick, 4, 8));
        int heals = 0;
        for (std::uint32_t tick = 5; tick <= 12; ++tick)
            if (SeedHeals(tick, 4, 8))
                ++heals;
        CHECK(heals == 8);
        CHECK(!SeedHeals(13, 4, 8));                        // a tick past the bloom
        CHECK(SeedHeals(1, 0, 8));                          // no growing time: the first tick heals
        CHECK(!SeedHeals(5, 4, 0));
        CHECK(!SeedHeals(5, -1, 8));
        CHECK(kSeedDistance > 0.0f && kSeedDistance <= 1.0f);
        CHECK(kSeedTailMs > 0u);
    }

    void TestWildshape()
    {
        CHECK(ShowWildshape(false, false, false));
        CHECK(!ShowWildshape(true, false, false));          // a druid form keeps its own model
        CHECK(!ShowWildshape(false, true, false));          // a transform keeps its own
        CHECK(!ShowWildshape(false, false, true));          // mounted
        CHECK(UndoWildshape(true, kWildshapeDisplayId));
        CHECK(!UndoWildshape(false, kWildshapeDisplayId));  // never shown
        CHECK(!UndoWildshape(true, 1234));                  // a later form shows: keep it
        CHECK(kWildshapeDisplayId == 20180u);
    }

    void TestSpread()
    {
        CHECK(SpreadTakes(HitKind::Direct, false));
        CHECK(SpreadTakes(HitKind::SpellDirect, false));
        CHECK(!SpreadTakes(HitKind::Periodic, false));      // periodic ticks excluded (G14 A)
        CHECK(!SpreadTakes(HitKind::Other, false));
        CHECK(!SpreadTakes(HitKind::Direct, true));         // never the wearer's own damage

        CHECK(SpreadPart(1000, 30) == 300u);
        CHECK(SpreadPart(1, 30) == 0u);                     // rounded down
        CHECK(SpreadPart(999, 30) == 299u);
        CHECK(SpreadPart(1000, 0) == 0u);
        CHECK(SpreadPart(1000, 100) == 1000u);
        CHECK(SpreadPart(4000000000u, 30) == 1200000000u);  // no overflow

        // 300 over 6 ticks: 50 each, nothing left.
        Spread spread = AddPart(Spread{}, 300, 6);
        CHECK(spread.remaining == 300u && spread.ticksLeft == 6u);
        std::uint64_t dealt = 0;
        for (int i = 0; i < 6; ++i)
        {
            std::uint64_t const tick = SpreadTickAmount(spread, false);
            CHECK(tick == 50u);
            dealt += tick;
            spread = AfterTick(spread, tick);
        }
        CHECK(dealt == 300u && spread.remaining == 0u && spread.ticksLeft == 0u);
        CHECK(SpreadTickAmount(spread, false) == 0u);

        // A new part re-spreads the rest over a fresh 6 ticks.
        spread = AddPart(Spread{}, 300, 6);
        spread = AfterTick(spread, SpreadTickAmount(spread, false));
        spread = AfterTick(spread, SpreadTickAmount(spread, false));
        CHECK(spread.remaining == 200u && spread.ticksLeft == 4u);
        spread = AddPart(spread, 100, 6);
        CHECK(spread.remaining == 300u && spread.ticksLeft == 6u);

        // An uneven total: the rounding remainder comes out by the last tick, never lost.
        spread = AddPart(Spread{}, 101, 6);
        dealt = 0;
        for (int i = 0; i < 6; ++i)
        {
            std::uint64_t const tick = SpreadTickAmount(spread, false);
            dealt += tick;
            spread = AfterTick(spread, tick);
        }
        CHECK(dealt == 101u && spread.remaining == 0u);

        // The last tick forces the rest out.
        spread = AddPart(Spread{}, 600, 6);
        CHECK(SpreadTickAmount(spread, true) == 600u);
        CHECK(AfterTick(spread, 600).remaining == 0u);
        CHECK(AfterTick(Spread{}, 5).ticksLeft == 0u);      // never wraps
    }

    void TestGaze()
    {
        CHECK(GazeGrowth(1, 8) == 1);
        CHECK(GazeGrowth(4, 8) == 4);
        CHECK(GazeGrowth(8, 8) == 8);
        CHECK(GazeGrowth(9, 8) == 8);                       // a stray extra tick stays at the last size
        CHECK(GazeGrowth(0, 8) == 1);
        CHECK(GazeGrowth(3, 0) == 0);
        std::int32_t total = 0;
        for (std::uint32_t tick = 1; tick <= 8; ++tick)
            total += GazeGrowth(tick, 8);
        CHECK(total == 36);
        CHECK(GazeTotal(8) == 36);
        CHECK(GazeTotal(1) == 1);
        CHECK(GazeTotal(0) == 0);

        CHECK(GazeLands(true, true, true, true));
        CHECK(!GazeLands(false, true, true, true));
        CHECK(!GazeLands(true, false, true, true));
        CHECK(!GazeLands(true, true, false, true));
        CHECK(!GazeLands(true, true, true, false));
    }

    HotCast OwnHot()
    {
        HotCast c;
        c.ownCast = true;
        c.appliesHealOverTime = true;
        c.friendlyTarget = true;
        return c;
    }

    void TestCuffs()
    {
        CHECK(CuffsCopies(OwnHot()));
        HotCast c = OwnHot();
        c.ownCast = false;
        CHECK(!CuffsCopies(c));                             // a pet's or another player's heal
        c = OwnHot();
        c.triggered = true;
        CHECK(!CuffsCopies(c));                             // a triggered spell (a copy raises no proc either)
        c = OwnHot();
        c.fromItem = true;
        CHECK(!CuffsCopies(c));
        c = OwnHot();
        c.appliesHealOverTime = false;
        CHECK(!CuffsCopies(c));                             // a direct heal only
        c = OwnHot();
        c.friendlyTarget = false;
        CHECK(!CuffsCopies(c));

        CHECK(CuffsReady(0, 0));                            // never used
        std::uint64_t const readyAt = CuffsReadyAt(10000, 20);
        CHECK(readyAt == 30000u);
        CHECK(!CuffsReady(29999, readyAt));
        CHECK(CuffsReady(30000, readyAt));
        CHECK(CuffsReadyAt(10000, 0) == 10000u);
        CHECK(CuffsReadyAt(10000, -5) == 10000u);
    }

    CancelledCast Interruptible()
    {
        CancelledCast c;
        c.preventionSilence = true;
        c.interruptFlag = true;
        return c;
    }

    void TestGavel()
    {
        // The stamp: Spell::EffectInterruptCast's conditions, never by itself, never a player side caster.
        CHECK(StampsInterrupt(Interruptible()));
        CancelledCast c = Interruptible();
        c.bySelf = true;
        CHECK(!StampsInterrupt(c));                         // moved, cancelled it itself
        c = Interruptible();
        c.preventionSilence = false;
        CHECK(!StampsInterrupt(c));                         // a pacify-type spell: no interrupt stops it
        c = Interruptible();
        c.interruptFlag = false;
        CHECK(!StampsInterrupt(c));                         // a cast with no interrupt flag
        c = Interruptible();
        c.playerSide = true;
        CHECK(!StampsInterrupt(c));                         // PvE only
        c = Interruptible();
        c.channeled = true;
        CHECK(!StampsInterrupt(c));                         // a channel needs the channel interrupt flag ...
        c.channelInterruptFlag = true;
        CHECK(StampsInterrupt(c));
        c.interruptFlag = false;
        CHECK(StampsInterrupt(c));                          // ... and only that one
        c = Interruptible();
        c.channelInterruptFlag = true;
        c.interruptFlag = false;
        CHECK(!StampsInterrupt(c));                         // a cast reads the cast flag, not the channel one

        // The stamp counts only in its own game tick.
        CHECK(!StampedThisTick(InterruptStamp{}, 0));       // none
        CHECK(!StampedThisTick(InterruptStamp{}, 5000));
        CHECK(StampedThisTick(InterruptStamp{ 5000, 7 }, 5000));
        CHECK(!StampedThisTick(InterruptStamp{ 5000, 7 }, 5001));   // an older cancel (a stun a tick before)
        CHECK(!StampedThisTick(InterruptStamp{ 5001, 7 }, 5000));

        // The credit.
        InterruptCredit credit;
        credit.casterIsPlayer = true;
        credit.casterAlive = true;
        credit.wearsGavel = true;
        credit.spellInterrupts = true;
        credit.hitStampedTarget = true;
        CHECK(GavelCredits(credit));
        InterruptCredit no = credit;
        no.casterIsPlayer = false;
        CHECK(!GavelCredits(no));                           // a pet's Spell Lock (G11 A)
        no = credit;
        no.casterAlive = false;
        CHECK(!GavelCredits(no));
        no = credit;
        no.wearsGavel = false;
        CHECK(!GavelCredits(no));
        no = credit;
        no.spellInterrupts = false;
        CHECK(!GavelCredits(no));                           // a stun stopped it, not an interrupt
        no = credit;
        no.hitStampedTarget = false;
        CHECK(!GavelCredits(no));                           // nothing was casting, or the kick missed
    }

    void TestChain()
    {
        // Five landed hits on one target: the fifth strikes, the count starts again.
        ChainCount count;
        int strikes = 0;
        for (int hit = 1; hit <= 5; ++hit)
        {
            ChainStep const step = CountChainHit(count, 42, 5);
            count = step.next;
            CHECK(step.strike == (hit == 5));
            if (step.strike)
                ++strikes;
        }
        CHECK(strikes == 1 && count.target == 42u && count.count == 0u);

        // Ten hits: two strikes, on the 5th and the 10th.
        count = ChainCount{};
        strikes = 0;
        for (int hit = 1; hit <= 10; ++hit)
        {
            ChainStep const step = CountChainHit(count, 42, 5);
            count = step.next;
            if (step.strike)
                ++strikes;
        }
        CHECK(strikes == 2);

        // A hit on another target restarts the count there, at one.
        count = ChainCount{ 42, 4 };
        ChainStep step = CountChainHit(count, 43, 5);
        CHECK(!step.strike && step.next.target == 43u && step.next.count == 1u);
        // Back on the first target: the count starts over (one counter per wearer, G16 A, not one per target).
        step = CountChainHit(step.next, 42, 5);
        CHECK(!step.strike && step.next.target == 42u && step.next.count == 1u);

        // The fourth then the fifth.
        step = CountChainHit(ChainCount{ 42, 3 }, 42, 5);
        CHECK(!step.strike && step.next.count == 4u);
        step = CountChainHit(step.next, 42, 5);
        CHECK(step.strike && step.next.count == 0u && step.next.target == 42u);

        // No target or no count: nothing changes.
        step = CountChainHit(ChainCount{ 42, 2 }, 0, 5);
        CHECK(!step.strike && step.next.target == 42u && step.next.count == 2u);
        step = CountChainHit(ChainCount{ 42, 2 }, 42, 0);
        CHECK(!step.strike && step.next.count == 2u);
        step = CountChainHit(ChainCount{}, 42, 1);
        CHECK(step.strike && step.next.count == 0u);        // every hit at 1
    }

    void TestPauldrons()
    {
        // 1000 maximum health, the line at 30% (300).
        CHECK(PauldronsTrigger(299, 1, 1000, 30, false));   // 300 -> 299: the crossing
        CHECK(PauldronsTrigger(100, 500, 1000, 30, false)); // 600 -> 100
        CHECK(!PauldronsTrigger(300, 100, 1000, 30, false));    // 400 -> 300: still at the line
        CHECK(!PauldronsTrigger(250, 40, 1000, 30, false)); // 290 -> 250: already below
        CHECK(!PauldronsTrigger(299, 1, 1000, 30, true));   // the lockout is on
        CHECK(!PauldronsTrigger(0, 500, 1000, 30, false));  // the hit killed: nothing to guard
        CHECK(!PauldronsTrigger(299, 0, 1000, 30, false));  // no damage
        CHECK(!PauldronsTrigger(299, 1, 0, 30, false));
        CHECK(!PauldronsTrigger(299, 1, 1000, 0, false));
        // Large health pools: no overflow.
        CHECK(PauldronsTrigger(1199999999u, 2000000000u, 4000000000u, 30, false));
        CHECK(!PauldronsTrigger(1200000000u, 2000000000u, 4000000000u, 30, false));
    }
}

int main()
{
    TestIds();
    TestTierIds();
    TestOneRollPerCast();
    TestPayoutTarget();
    TestVineJump();
    TestHealPicks();
    TestSeed();
    TestWildshape();
    TestSpread();
    TestGaze();
    TestCuffs();
    TestGavel();
    TestChain();
    TestPauldrons();
    return Report("dire_maul_hard_mode_items_test");
}
