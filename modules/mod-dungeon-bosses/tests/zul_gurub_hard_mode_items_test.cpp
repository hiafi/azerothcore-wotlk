// Host tests for ZulGurubHardModeItemsLogic.h (the Zul'Gurub gear stage, ZGG-FX1): the ids sit in the
// `zul_gurub_items` reservation and clear the item spell copy ranges and the build's `zul_gurub` block, the
// once-per-cast stamp, the payout's victim rule (in combat, no crowd control a later tick would break), the Censer's
// heal rule, the ground's most-injured pick and its cap, and the spiderling's stay rule and look numbers. ZGG-FX2:
// its ids and creatures, the landed-hit rule, the Shroud's idle clock, the panther's stay rule, the spread and siphon
// enemy pick (never a player side unit, never an enemy out of the fight), Corrupted Blood's end rule and linear jump
// cap, the loa picker and stay rule, and the Scepter's heal rule and share. ZGG-FX3 (the designer rulings): the
// Fang's one roll per cleave (ZGG-R m3), the dive's line, cap and split, Tiger's Rend's release, the Shroud's fixed
// clock and better attack power, and the Staff's two payouts.
#include "../src/ZulGurub/ZulGurubHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>
#include <vector>

using namespace ZulGurubHardModeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsZulGurubItems.first == 216400u);
        CHECK(kSpellsZulGurubItems.last == 216499u);
        CHECK(kSpellsListEffects.first == 216400u && kSpellsListEffects.last == 216419u);
        CHECK(kSpellsHardModeFx1.first == 216420u && kSpellsHardModeFx1.last == 216449u);
        CHECK(kSpellsHardModeFx2.first == 216450u && kSpellsHardModeFx2.last == 216499u);
        CHECK(kCreaturesZulGurubItems.first == 301340u && kCreaturesZulGurubItems.last == 301349u);

        std::uint32_t expected = kSpellsHardModeFx1.first;
        for (std::uint32_t id : { SPELL_HIREEKS_SCREECH, SPELL_WINGS_OF_VENGEANCE, SPELL_VENGEFUL_DIVE,
                 SPELL_HETHISS_SHED_FANG, SPELL_HETHISS_VENOM, SPELL_CENSER_OF_SERENITY, SPELL_SERENE_CLEANSE,
                 SPELL_BLESSED_GROUND, SPELL_BLESSED_GROUND_HEAL, SPELL_SHADRAS_SPINNERET,
                 SPELL_BROODMOTHERS_SILK_LEGGINGS, SPELL_SPIDERLING_BITE, SPELL_BLESSED_GROUND_PULSE })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardModeFx1.Contains(id));
            CHECK(!kSpellsListEffects.Contains(id));
            CHECK(!kSpellsHardModeFx2.Contains(id));
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... and its second range
            CHECK(!(id >= 215400u && id <= 216399u));       // the dungeon build's `zul_gurub` spells
        }
        CHECK(kCreaturesZulGurubItems.Contains(NPC_BROODMOTHERS_SPIDERLING));
        CHECK(NPC_BROODMOTHERS_SPIDERLING == 301340u);
        CHECK(!(NPC_BROODMOTHERS_SPIDERLING >= 301400u && NPC_BROODMOTHERS_SPIDERLING <= 301519u));  // the build's
        CHECK(!(NPC_BROODMOTHERS_SPIDERLING >= 301300u && NPC_BROODMOTHERS_SPIDERLING <= 301339u));  // world bosses
    }

    void TestOneRollPerCast()
    {
        int spellA = 0;
        int spellB = 0;
        CastStamp const none{};
        CastStamp const first{ &spellA, 216422u, 1, 5000 };
        CHECK(!SameCast(none, first));                                      // nothing rolled yet
        CHECK(SameCast(first, first));                                      // the cast's second target
        CHECK(!SameCast(first, CastStamp{ &spellB, 216422u, 1, 5000 }));    // another Spell object
        CHECK(!SameCast(first, CastStamp{ &spellA, 12345u, 1, 5000 }));     // the address reused by another spell
        CHECK(!SameCast(first, CastStamp{ &spellA, 216422u, 2, 5000 }));    // the next cast of the same spell
        CHECK(!SameCast(first, CastStamp{ &spellA, 216422u, 1, 5100 }));    // a later update reusing the address
        CHECK(!SameCast(first, CastStamp{}));                               // an auto attack is always a new roll
        CHECK(!SameCast(CastStamp{}, CastStamp{}));
        CHECK(CastMoment(0, 7000) == 7000u);                                // an immediate spell: this update
        CHECK(CastMoment(6500, 7000) == 6500u);                             // a missile: its launch, for every target
    }

    void TestPayoutVictim()
    {
        PayoutTarget ok;
        ok.alive = true;
        ok.attackable = true;
        ok.inCombat = true;
        CHECK(PayoutReaches(ok, false));
        CHECK(PayoutReaches(ok, true));

        PayoutTarget idle = ok;
        idle.inCombat = false;                              // a bonus never pulls
        CHECK(!PayoutReaches(idle, false));
        CHECK(!PayoutReaches(idle, true));

        PayoutTarget dead = ok;
        dead.alive = false;
        CHECK(!PayoutReaches(dead, false));

        PayoutTarget friendly = ok;
        friendly.attackable = false;
        CHECK(!PayoutReaches(friendly, false));

        PayoutTarget sheeped = ok;
        sheeped.breakableCrowdControl = true;
        CHECK(PayoutReaches(sheeped, false));               // the hit itself already broke it
        CHECK(!PayoutReaches(sheeped, true));               // a bite ticking later must not break a fresh one
    }

    void TestCenser()
    {
        HealEvent heal;
        heal.spellId = 2061;                                // Flash Heal
        heal.amount = 1500;
        heal.hasTarget = true;
        CHECK(CenserRolls(heal));

        HealEvent overheal = heal;
        overheal.amount = 0;                                // all overhealing: the script passes GetEffectiveHeal()
        CHECK(!CenserRolls(overheal));

        HealEvent potion = heal;
        potion.fromItem = true;
        CHECK(!CenserRolls(potion));

        HealEvent beacon = heal;
        beacon.ignoresCasterModifiers = true;               // a heal sized from another heal
        CHECK(!CenserRolls(beacon));

        HealEvent own = heal;
        own.spellId = SPELL_BLESSED_GROUND_HEAL;            // never feeds itself
        CHECK(!CenserRolls(own));

        HealEvent noTarget = heal;
        noTarget.hasTarget = false;
        CHECK(!CenserRolls(noTarget));
    }

    void TestGroundPick()
    {
        CHECK(IsInjured(1, 2));
        CHECK(!IsInjured(2, 2));
        CHECK(!IsInjured(0, 2));                            // dead
        CHECK(LowerHealthFraction(1, 4, 1, 2));
        CHECK(!LowerHealthFraction(1, 2, 1, 2));
        CHECK(LowerHealthFraction(3000000000u, 4000000000u, 3999999999u, 4000000000u));  // no overflow

        std::vector<Ally> const around{
            { 1, 9000, 10000 },                             // 90%
            { 2, 10000, 10000 },                            // full: never healed
            { 3, 2000, 10000 },                             // 20%
            { 4, 0, 10000 },                                // dead: never healed
            { 5, 5000, 10000 },                             // 50%
            { 6, 3000, 6000 },                              // 50%, found after 5
            { 7, 7000, 10000 },                             // 70%
            { 8, 1000, 2000 },                              // 50%, found after 6
        };
        std::vector<Ally> const five = MostInjured(around, 5);
        CHECK(five.size() == 5u);
        std::vector<std::uint64_t> order;
        for (Ally const& ally : five)
            order.push_back(ally.id);
        CHECK((order == std::vector<std::uint64_t>{ 3, 5, 6, 8, 7 }));     // lowest first, ties in search order

        CHECK(MostInjured(around, 2).size() == 2u);
        CHECK(MostInjured(around, 0).empty());
        CHECK(MostInjured(around, -1).empty());
        CHECK(MostInjured(around, 40).size() == 6u);                       // every injured ally, no more
        CHECK(MostInjured({}, 5).empty());
        CHECK(MostInjured({ { 9, 100, 100 } }, 5).empty());                // nobody hurt: no heal cast
    }

    void TestSpiderling()
    {
        CHECK(SpiderlingStays(true, true, true));
        CHECK(!SpiderlingStays(false, true, true));         // the wearer died
        CHECK(!SpiderlingStays(true, false, true));         // the wearer left combat
        CHECK(!SpiderlingStays(true, true, false));         // the target died
        CHECK(kSpiderlingStayMs > 10000u);                  // outlasts the 10 sec bite (its end sends it away first)
        CHECK(kSpiderlingStayMs < 12000u);                  // ... and never lingers long after
        CHECK(SpiderlingDistance(2.0f) == 3.0f);
        CHECK(SpiderlingDistance(-1.0f) == kSpiderlingGap);
    }

    // ================================================================================================================
    // ZGG-FX2: Thekal, Arlokk and Hakkar

    void TestIdsFx2()
    {
        std::uint32_t expected = kSpellsHardModeFx2.first;
        for (std::uint32_t id : { SPELL_SHIRVALLAHS_OATH, SPELL_TIGERS_BLESSING, SPELL_TIGERS_REND, SPELL_SAVAGE_REND,
                 SPELL_BETHEKKS_SHROUD, SPELL_BETHEKKS_STALK, SPELL_BETHEKKS_AMBUSH, SPELL_MARK_OF_ARLOKK,
                 SPELL_MARK_OF_ARLOKK_MARK, SPELL_BLOOD_DRINK, SPELL_BLOOD_DRINK_HEAL,
                 SPELL_HEARTSPIKE, SPELL_CORRUPTED_BLOOD, SPELL_CORRUPTED_BLOOD_SPREAD, SPELL_BLOODLETTERS_LONGBOW,
                 SPELL_BLOODLETTERS_WOUND, SPELL_STAFF_OF_THE_BLOOD_PLEDGE, SPELL_HAKKARS_FAVOR,
                 SPELL_BULWARK_OF_THE_FIVE_LOA, SPELL_SHIRVALLAHS_AID, SPELL_BETHEKKS_AID, SPELL_HETHISS_AID,
                 SPELL_HIREEKS_AID, SPELL_SHADRAS_AID, SPELL_TIGERS_POUNCE, SPELL_SCEPTER_OF_THE_SOULFLAYER,
                 SPELL_SOUL_SIPHON, SPELL_SOUL_SIPHON_HEAL, SPELL_GATHERING_FURY, SPELL_BETHEKKS_AMBUSH_RANGED,
                 SPELL_HAKKARS_FAVOR_HEAL })
        {
            if (expected == 216459u)
                ++expected;                                 // retired by G-18 B (Zin'rokh is a Chance on hit)
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardModeFx2.Contains(id));
            CHECK(!kSpellsHardModeFx1.Contains(id));
            CHECK(!kSpellsListEffects.Contains(id));
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... and its second range
            CHECK(!(id >= 215400u && id <= 216399u));       // the dungeon build's `zul_gurub` spells
        }
        CHECK(expected == 216482u);                         // 216482-216499 spare

        std::uint32_t creature = NPC_SHADOW_PANTHER;
        CHECK(creature == 301341u);
        for (std::uint32_t id : { NPC_SHADOW_PANTHER, NPC_LOA_SHIRVALLAH, NPC_LOA_BETHEKK, NPC_LOA_HETHISS,
                 NPC_LOA_HIREEK, NPC_LOA_SHADRA })
        {
            CHECK(id == creature);
            ++creature;
            CHECK(kCreaturesZulGurubItems.Contains(id));
            CHECK(id != NPC_BROODMOTHERS_SPIDERLING);
            CHECK(!(id >= 301400u && id <= 301519u));      // the build's creatures
            CHECK(!(id >= 301300u && id <= 301339u));      // the world bosses'
        }
    }

    void TestLandedHit()
    {
        CHECK(LandedHit(kHitNormal));
        CHECK(LandedHit(kHitCritical));
        CHECK(LandedHit(kHitNormal | 0x400u));             // a hit partly absorbed still landed
        CHECK(!LandedHit(0x4u));                            // a miss
        CHECK(!LandedHit(0x10u));                           // a dodge
        CHECK(!LandedHit(0x20u));                           // a parry
        CHECK(!LandedHit(0u));
    }

    void TestStalk()
    {
        CHECK(StalkReady(5000, 0, 3));                      // the plain clock: 3 sec since 0
        CHECK(!StalkReady(12000, 10000, 3));                // 2 sec after
        CHECK(!StalkReady(12999, 10000, 3));
        CHECK(StalkReady(13000, 10000, 3));                 // 3 sec: ready
        CHECK(StalkReady(20000, 10000, 3));
        CHECK(!StalkReady(9000, 10000, 3));                 // a clock that went back never fires
        CHECK(StalkReady(10000, 10000, 0));                 // a zero amount: ready at once, never negative
        CHECK(StalkReady(10000, 10000, -5));

        // G-13 B: a fixed 20 sec clock from the last ambush, in combat only; no ambush yet arms at once
        CHECK(StalkArms(true, 3000, 0, 20));                // the first pull opens with an ambush
        CHECK(!StalkArms(false, 3000, 0, 20));              // never out of combat
        CHECK(!StalkArms(true, 119999, 100000, 20));        // 19.999 sec after the last ambush
        CHECK(StalkArms(true, 120000, 100000, 20));         // 20 sec: armed, whatever the wearer did meanwhile
        CHECK(!StalkArms(false, 200000, 100000, 20));
        CHECK(!StalkArms(true, 90000, 100000, 20));         // a clock that went back

        // G-13 C: the better attack power; a tie keeps melee
        CHECK(AmbushFor(2500.0f, 1800.0f) == SPELL_BETHEKKS_AMBUSH);
        CHECK(AmbushFor(900.0f, 2600.0f) == SPELL_BETHEKKS_AMBUSH_RANGED);     // a hunter
        CHECK(AmbushFor(2000.0f, 2000.0f) == SPELL_BETHEKKS_AMBUSH);
    }

    // ================================================================================================================
    // ZGG-FX3: the designer rulings

    // ZGG-R m3: the Fang goes through spell_zg_item_wound_on_hit, whose stamp makes a cleave roll once. A Whirlwind is
    // one Spell object reaching the proc check once per enemy in the same update: only the first enemy rolls.
    void TestFangCleaveRollsOnce()
    {
        int whirlwind = 0;
        CastStamp rolled{};
        int rolls = 0;
        for (int enemy = 0; enemy < 4; ++enemy)
        {
            CastStamp const now{ &whirlwind, 1680u, 0, 9000 };
            if (!SameCast(rolled, now))
            {
                rolled = now;
                ++rolls;
            }
        }
        CHECK(rolls == 1);
        CastStamp const next{ &whirlwind, 1680u, 0, 15000 };   // the next Whirlwind rolls again
        CHECK(!SameCast(rolled, next));
        int swings = 0;
        for (int swing = 0; swing < 3; ++swing)                 // auto attacks carry no spell: each one rolls
            if (!SameCast(rolled, CastStamp{}))
                ++swings;
        CHECK(swings == 3);
    }

    void TestDiveLine()
    {
        LineSpot const wearer{ 0.0f, 0.0f };
        LineSpot const target{ 5.0f, 0.0f };
        float const length = 8.0f;
        CHECK(BehindInLine(wearer, target, LineSpot{ 9.0f, 0.0f }, 0.0f, length) == 4.0f);   // straight behind
        CHECK(BehindInLine(wearer, target, LineSpot{ 13.0f, 2.0f }, 0.0f, length) > 0.0f);   // the far edge
        CHECK(BehindInLine(wearer, target, LineSpot{ 14.0f, 0.0f }, 0.0f, length) < 0.0f);   // beyond 8 yd
        CHECK(BehindInLine(wearer, target, LineSpot{ 14.0f, 0.0f }, 1.5f, length) > 0.0f);   // its hit box reaches
        CHECK(BehindInLine(wearer, target, LineSpot{ 8.0f, 3.0f }, 0.0f, length) < 0.0f);    // off to the side
        CHECK(BehindInLine(wearer, target, LineSpot{ 8.0f, 3.0f }, 1.0f, length) > 0.0f);    // a big one reaches in
        CHECK(BehindInLine(wearer, target, LineSpot{ 3.0f, 0.0f }, 0.0f, length) < 0.0f);    // between: in front
        CHECK(BehindInLine(wearer, target, LineSpot{ 5.0f, 1.0f }, 0.0f, length) < 0.0f);    // beside the target
        CHECK(BehindInLine(target, target, LineSpot{ 9.0f, 0.0f }, 0.0f, length) < 0.0f);    // no direction
        // any direction: a diagonal line
        CHECK(BehindInLine(LineSpot{ 0.0f, 0.0f }, LineSpot{ 3.0f, 3.0f }, LineSpot{ 6.0f, 6.0f }, 0.0f, length)
            > 0.0f);
        CHECK(BehindInLine(LineSpot{ 0.0f, 0.0f }, LineSpot{ 3.0f, 3.0f }, LineSpot{ 6.0f, 0.0f }, 0.0f, length)
            < 0.0f);
    }

    void TestDiveTargets()
    {
        std::vector<DiveCandidate> const pack{ { 2, true, 6.0f }, { 3, true, 1.0f }, { 4, false, 2.0f },
            { 5, true, -1.0f }, { 6, true, 3.0f }, { 7, true, 4.0f }, { 8, true, 5.0f }, { 1, true, 2.0f } };
        // the target first, then the nearest behind; out of combat (4), out of line (5) and the target's own entry
        // (1) never count; the cap holds the total
        CHECK((DiveTargets(1, pack, 5) == std::vector<std::uint64_t>{ 1, 3, 6, 7, 8 }));
        CHECK((DiveTargets(1, pack, 3) == std::vector<std::uint64_t>{ 1, 3, 6 }));
        CHECK((DiveTargets(1, pack, 1) == std::vector<std::uint64_t>{ 1 }));
        CHECK((DiveTargets(1, pack, 0) == std::vector<std::uint64_t>{ 1 }));
        CHECK((DiveTargets(1, {}, 5) == std::vector<std::uint64_t>{ 1 }));                  // a boss alone

        // the split: one target takes the whole dive; a line shares it, so the total never grows
        CHECK(DiveShare(715, 1) == 715);
        CHECK(DiveShare(715, 0) == 715);
        CHECK(DiveShare(715, 5) == 143);
        CHECK(DiveShare(700, 2) * 2 == 700);
    }

    void TestRend()
    {
        CHECK(!RendReleases(1, 3));
        CHECK(!RendReleases(2, 3));
        CHECK(RendReleases(3, 3));                          // the third stack Rends
        CHECK(RendReleases(4, 3));
        CHECK(!RendReleases(5, 0));                         // no cap in the data: never
    }

    void TestPledge()
    {
        HealEvent heal;
        heal.spellId = 2061;
        heal.amount = 1200;
        heal.hasTarget = true;
        CHECK(PledgeHealRolls(heal));
        HealEvent own = heal;
        own.spellId = SPELL_HAKKARS_FAVOR_HEAL;            // never feeds itself
        CHECK(!PledgeHealRolls(own));
        HealEvent overheal = heal;
        overheal.amount = 0;
        CHECK(!PledgeHealRolls(overheal));
        HealEvent potion = heal;
        potion.fromItem = true;
        CHECK(!PledgeHealRolls(potion));
        CHECK(HealRolls(heal, SPELL_BLESSED_GROUND_HEAL) == CenserRolls(heal));

        PayoutTarget enemy;
        enemy.alive = true;
        enemy.attackable = true;
        enemy.inCombat = true;
        CHECK(PledgeStrikes(enemy, false));
        CHECK(!PledgeStrikes(enemy, true));                 // never a player side unit
        PayoutTarget sheep = enemy;
        sheep.breakableCrowdControl = true;
        CHECK(!PledgeStrikes(sheep, false));
        PayoutTarget idle = enemy;
        idle.inCombat = false;
        CHECK(!PledgeStrikes(idle, false));
    }

    void TestPanther()
    {
        CHECK(PantherStays(true, true, true));
        CHECK(!PantherStays(false, true, true));            // the wearer died
        CHECK(!PantherStays(true, false, true));            // the wearer left combat
        CHECK(!PantherStays(true, true, false));            // the target died
        CHECK(kPantherStayMs > 10000u);                     // outlasts the 10 sec mark
        CHECK(kPantherStayMs < 12000u);
    }

    EnemyCandidate Eligible(std::uint64_t id, float distance)
    {
        EnemyCandidate enemy;
        enemy.id = id;
        enemy.distance = distance;
        enemy.alive = true;
        enemy.attackable = true;
        enemy.engaged = true;
        enemy.inSight = true;
        return enemy;
    }

    void TestEnemyPick()
    {
        float const radius = 8.0f;
        CHECK(EnemyEligible(Eligible(1, 3.0f), radius));
        CHECK(EnemyEligible(Eligible(1, 8.0f), radius));     // at the edge
        CHECK(!EnemyEligible(Eligible(1, 8.5f), radius));    // beyond it

        EnemyCandidate player = Eligible(2, 1.0f);
        player.playerSide = true;                            // a player, a pet or a charmed player: never
        CHECK(!EnemyEligible(player, radius));
        EnemyCandidate idle = Eligible(3, 1.0f);
        idle.engaged = false;                                // not fighting the wearer or the group: never pulled
        CHECK(!EnemyEligible(idle, radius));
        EnemyCandidate sheeped = Eligible(4, 1.0f);
        sheeped.breakableCrowdControl = true;
        CHECK(!EnemyEligible(sheeped, radius));
        EnemyCandidate infected = Eligible(5, 1.0f);
        infected.carriesBlood = true;                        // a spread never overwrites the wearer's blood
        CHECK(!EnemyEligible(infected, radius));
        EnemyCandidate hidden = Eligible(6, 1.0f);
        hidden.inSight = false;
        CHECK(!EnemyEligible(hidden, radius));
        EnemyCandidate dead = Eligible(7, 1.0f);
        dead.alive = false;
        CHECK(!EnemyEligible(dead, radius));
        EnemyCandidate friendly = Eligible(8, 1.0f);
        friendly.attackable = false;
        CHECK(!EnemyEligible(friendly, radius));

        // the nearest eligible wins; every closer one is refused for its own reason
        std::vector<EnemyCandidate> const around{ player, idle, sheeped, infected, hidden, dead, friendly,
            Eligible(9, 6.0f), Eligible(10, 4.0f), Eligible(11, 4.0f), Eligible(12, 9.0f) };
        int const pick = NearestEligible(around, radius);
        CHECK(pick == 8);                                    // id 10: 4 yd, found before id 11 at the same distance
        CHECK(NearestEligible({ player, idle, Eligible(12, 9.0f) }, radius) == -1);   // nobody: no jump
        CHECK(NearestEligible({}, radius) == -1);
        CHECK(NearestEligible({ player }, 100.0f) == -1);    // a player is never picked, however wide the reach
    }

    void TestCorruptedBlood()
    {
        CHECK(BloodStays(true, true, true, true, false));
        CHECK(!BloodStays(false, true, true, true, false));  // the wearer died
        CHECK(!BloodStays(true, false, true, true, false));  // the wearer left combat: it never outlives the fight
        CHECK(!BloodStays(true, true, false, true, false));  // the carrier died
        CHECK(!BloodStays(true, true, true, false, false));  // the carrier left combat (evaded, reset)
        CHECK(!BloodStays(true, true, true, true, true));    // the carrier was mind controlled: player side now

        // linear: only the first infection jumps, up to its cap; a copy never does
        CHECK(BloodJumps(SPELL_CORRUPTED_BLOOD, 0, 3));
        CHECK(BloodJumps(SPELL_CORRUPTED_BLOOD, 2, 3));
        CHECK(!BloodJumps(SPELL_CORRUPTED_BLOOD, 3, 3));     // the cap
        CHECK(!BloodJumps(SPELL_CORRUPTED_BLOOD, 0, 0));
        CHECK(!BloodJumps(SPELL_CORRUPTED_BLOOD, -1, 3));
        CHECK(!BloodJumps(SPELL_CORRUPTED_BLOOD_SPREAD, 0, 3));
        int jumps = 0;
        for (int tick = 0; tick < 5; ++tick)                 // a full 10 sec: five ticks pass it on three times
            if (BloodJumps(SPELL_CORRUPTED_BLOOD, jumps, 3))
                ++jumps;
        CHECK(jumps == 3);

        PayoutTarget ok;
        ok.alive = true;
        ok.attackable = true;
        ok.inCombat = true;
        CHECK(BloodTakes(ok, false));
        CHECK(!BloodTakes(ok, true));                        // a player or a unit a player controls: never
        PayoutTarget idle = ok;
        idle.inCombat = false;
        CHECK(!BloodTakes(idle, false));
        PayoutTarget sheeped = ok;
        sheeped.breakableCrowdControl = true;
        CHECK(!BloodTakes(sheeped, false));                  // a later tick would break it
    }

    void TestLoa()
    {
        std::vector<std::uint32_t> aids;
        for (std::uint32_t roll = 0; roll < kLoaCount; ++roll)
            aids.push_back(LoaAidForRoll(roll));
        CHECK((aids == std::vector<std::uint32_t>{ SPELL_SHIRVALLAHS_AID, SPELL_BETHEKKS_AID, SPELL_HETHISS_AID,
            SPELL_HIREEKS_AID, SPELL_SHADRAS_AID }));        // each of the five, once
        CHECK(LoaAidForRoll(kLoaCount) == SPELL_SHIRVALLAHS_AID);   // a roll past the end wraps
        CHECK(LoaAidForRoll(7) == SPELL_HETHISS_AID);

        CHECK(LoaCreatureFor(SPELL_SHIRVALLAHS_AID) == NPC_LOA_SHIRVALLAH);
        CHECK(LoaCreatureFor(SPELL_BETHEKKS_AID) == NPC_LOA_BETHEKK);
        CHECK(LoaCreatureFor(SPELL_HETHISS_AID) == NPC_LOA_HETHISS);
        CHECK(LoaCreatureFor(SPELL_HIREEKS_AID) == NPC_LOA_HIREEK);
        CHECK(LoaCreatureFor(SPELL_SHADRAS_AID) == NPC_LOA_SHADRA);
        CHECK(LoaCreatureFor(SPELL_TIGERS_POUNCE) == 0u);
        CHECK(LoaCreatureFor(SPELL_BULWARK_OF_THE_FIVE_LOA) == 0u);

        CHECK(LoaStays(true, true));
        CHECK(!LoaStays(false, true));
        CHECK(!LoaStays(true, false));
        CHECK(kLoaStayMs > 10000u && kLoaStayMs < 12000u);
        CHECK(kLoaFollowDistance > 0.0f);
    }

    void TestSoulflayer()
    {
        HealEvent heal;
        heal.spellId = 2061;
        heal.amount = 1500;
        heal.hasTarget = true;
        CHECK(SoulflayerRolls(heal));
        HealEvent own = heal;
        own.spellId = SPELL_SOUL_SIPHON_HEAL;                // never feeds itself
        CHECK(!SoulflayerRolls(own));
        HealEvent overheal = heal;
        overheal.amount = 0;                                 // all overhealing: the script passes GetEffectiveHeal()
        CHECK(!SoulflayerRolls(overheal));
        HealEvent potion = heal;
        potion.fromItem = true;
        CHECK(!SoulflayerRolls(potion));
        HealEvent beacon = heal;
        beacon.ignoresCasterModifiers = true;
        CHECK(!SoulflayerRolls(beacon));

        // the share: the five most injured get the heal, the rest and the unhurt get nothing
        std::vector<Ally> const around{ { 1, 100, 1000 }, { 2, 900, 1000 }, { 3, 1000, 1000 }, { 4, 500, 1000 },
            { 5, 200, 1000 }, { 6, 300, 1000 }, { 7, 400, 1000 } };
        std::vector<Ally> const five = MostInjured(around, 5);
        std::vector<std::uint64_t> order;
        for (Ally const& ally : five)
            order.push_back(ally.id);
        CHECK((order == std::vector<std::uint64_t>{ 1, 5, 6, 7, 4 }));
    }
}

int main()
{
    TestIds();
    TestOneRollPerCast();
    TestPayoutVictim();
    TestCenser();
    TestGroundPick();
    TestSpiderling();
    TestIdsFx2();
    TestLandedHit();
    TestStalk();
    TestPanther();
    TestEnemyPick();
    TestCorruptedBlood();
    TestLoa();
    TestSoulflayer();
    TestFangCleaveRollsOnce();
    TestDiveLine();
    TestDiveTargets();
    TestRend();
    TestPledge();
    return Report("zul_gurub_hard_mode_items_test");
}
