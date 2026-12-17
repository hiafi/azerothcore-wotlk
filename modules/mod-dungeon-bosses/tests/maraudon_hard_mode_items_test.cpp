// Host tests for MaraudonHardModeItemsLogic.h (the Maraudon gear stage, MARG-HM): the ids sit in the
// `maraudon_items` reservation's hard mode slice and clear the list slice, the item spell copy pools and the build's
// planned `maraudon` block; IsItemSpell (the Haunting Mark skip) in both write states; the Blade's and the Chain's hit
// rule (filters before the one roll); the Khan's path and travel and its landing; Bond of Stone's hit counter, its cap
// and the burst; Zaetar's helpful-spell and ally rule, the one bloom per wearer and the tick's ally filter; Grief's one
// stack per cast.
#include "../src/Maraudon/MaraudonHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace MaraudonHardModeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsMaraudonItems.first == 218940u && kSpellsMaraudonItems.last == 218999u);
        CHECK(kSpellsHardModeEffects.first == 218970u && kSpellsHardModeEffects.last == 218989u);
        CHECK(kSpellsHardModeDeclared.first == 218970u && kSpellsHardModeDeclared.last == 218982u);
        CHECK(kCreaturesHardModeEffects.first == 301381u && kCreaturesHardModeEffects.last == 301382u);

        std::uint32_t expected = kSpellsHardModeEffects.first;
        for (std::uint32_t id : { SPELL_BLADE_OF_ETERNAL_DARKNESS, SPELL_ENGULFING_SHADOWS,
                 SPELL_ENGULFING_SHADOWS_MANA, SPELL_CHAIN_OF_THE_FIRST_KHANS, SPELL_CALL_OF_THE_FIRST_KHANS,
                 SPELL_CHARGE_OF_THE_FIRST_KHAN, SPELL_BOND_OF_STONE, SPELL_SHATTERED_BOND, SPELL_ZAETARS_LAST_BREATH,
                 SPELL_ZAETARS_BLOOM, SPELL_ZAETARS_BLOOM_HEAL, SPELL_MOTHERS_GRIEF, SPELL_GRIEF })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardModeEffects.Contains(id));
            CHECK(kSpellsHardModeDeclared.Contains(id));
            CHECK(kSpellsMaraudonItems.Contains(id));
            CHECK(!kSpellsListEffects.Contains(id));        // FX's list effects
            CHECK(!(id >= 218990u && id <= 218999u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
            CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
            CHECK(!(id >= 218860u && id <= 218939u));       // the Razorfen Downs gear
            CHECK(id < 222300u);                            // the build's planned spells start there
            CHECK(IsDeclared(id) && IsItemSpell(id));
        }
        CHECK(expected == 218983u);
        CHECK(!kSpellsHardModeDeclared.Contains(218969u));  // FX's last list id
        CHECK(!kSpellsHardModeDeclared.Contains(218939u));  // the Razorfen Downs gear's last id

        for (std::uint32_t npc : { NPC_SPECTRAL_KHAN, NPC_ZAETARS_BLOOM })
        {
            CHECK(kCreaturesHardModeEffects.Contains(npc));
            CHECK(kCreaturesMaraudonItems.Contains(npc));
            CHECK(!kCreaturesListEffects.Contains(npc));    // FX's mine
        }
    }

    void TestIsItemSpell()
    {
        // not ours: a stock spell (845 Cleave, 42842 Frostbolt) and FX's list effects
        CHECK(!IsItemSpell(845u) && !IsItemSpell(42842u));
        CHECK(!IsItemSpell(218956u));                       // FX's Wound (MaraudonItems::IsItemSpell's)
        CHECK(!IsItemSpell(218939u));                       // the Razorfen Downs gear's last id
        // every copy the generated table holds of a declared spell (none before the write run, the tier copies
        // after it) is ours; a copy of another stage's spell is not
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            CHECK(IsItemSpell(copy.copy) == IsDeclared(copy.base));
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

    void TestEnemyHitRolls()
    {
        CastStamp rolled;
        CastStamp const shadowBolt = Stamp(0, 686, 1, 1000);
        CHECK(EnemyHitRolls(rolled, shadowBolt, Own(), Enemy()));
        CHECK(!EnemyHitRolls(rolled, shadowBolt, Own(), Enemy()));             // the same cast: one roll
        CHECK(EnemyHitRolls(rolled, Stamp(0, 686, 2, 2500), Own(), Enemy()));  // the next cast rolls
        CastStamp swings;
        CHECK(EnemyHitRolls(swings, CastStamp{}, Own(), Enemy()));             // an auto attack: its own attempt
        CHECK(EnemyHitRolls(swings, CastStamp{}, Own(), Enemy()));

        // filters first: an Arcane Explosion whose first enemy is refused still rolls for a later one
        CastStamp areaRolled;
        CastStamp const explosion = Stamp(1, 1449, 1, 4000);
        PayoutTarget sheeped = Enemy();
        sheeped.breakableCrowdControl = true;
        CHECK(!EnemyHitRolls(areaRolled, explosion, Own(), sheeped));
        CHECK(EnemyHitRolls(areaRolled, explosion, Own(), Enemy()));
        CHECK(!EnemyHitRolls(areaRolled, explosion, Own(), Enemy()));          // then one roll for the cast

        // the mutations
        CastStamp fresh;
        ProcCast item = Own();
        item.fromItem = true;
        CHECK(!EnemyHitRolls(fresh, Stamp(2, 1, 1, 1), item, Enemy()));       // an item's spell (a grenade)
        ProcCast other = Own();
        other.actorIsWearer = false;
        CHECK(!EnemyHitRolls(fresh, Stamp(2, 1, 1, 1), other, Enemy()));
        ProcCast dead = Own();
        dead.wearerAlive = false;
        CHECK(!EnemyHitRolls(fresh, Stamp(2, 1, 1, 1), dead, Enemy()));
        PayoutTarget idle = Enemy();
        idle.inCombat = false;
        CHECK(!EnemyHitRolls(fresh, Stamp(2, 1, 1, 1), Own(), idle));         // a bonus never pulls
        PayoutTarget player = Enemy();
        player.playerSide = true;
        CHECK(!EnemyHitRolls(fresh, Stamp(2, 1, 1, 1), Own(), player));       // PvE items: never a player side unit
        CHECK(!EnemyHitRolls(fresh, Stamp(2, 1, 1, 1), Own(), PayoutTarget{}));
        CHECK(EnemyHitRolls(fresh, Stamp(2, 1, 1, 1), Own(), Enemy()));       // none of them spent the roll
    }

    void TestKhanTravel()
    {
        CHECK(KhanHasPath(true, 0x01));                     // PATHFIND_NORMAL
        CHECK(KhanHasPath(true, 0x01 | 0x02));              // a shortcut is still a path
        CHECK(!KhanHasPath(false, 0x01));                   // the generator failed
        CHECK(!KhanHasPath(true, kPathNoPath));
        CHECK(!KhanHasPath(true, 0x01 | kPathIncomplete));  // a partial path (a cave ledge): the hit lands at once

        CHECK(KhanArrivalMs(15.0f, 30.0f, true, 1500) == 500u);    // 15 yd at 30 yd a second
        CHECK(KhanArrivalMs(30.0f, 30.0f, true, 1500) == 1000u);
        CHECK(KhanArrivalMs(90.0f, 30.0f, true, 1500) == 1500u);   // capped: a far enemy is not hit seconds later
        CHECK(KhanArrivalMs(15.0f, 30.0f, false, 1500) == 0u);     // no path: at once
        CHECK(KhanArrivalMs(0.0f, 30.0f, true, 1500) == 0u);       // already there
        CHECK(KhanArrivalMs(15.0f, 0.0f, true, 1500) == 0u);       // no speed: at once, never a division by 0
        CHECK(KhanArrivalMs(20.0f, 30.0f, true, 1500) < KhanArrivalMs(40.0f, 30.0f, true, 1500));

        CHECK(KhanLands(true, Enemy()));
        CHECK(!KhanLands(false, Enemy()));                  // the wearer left the map or instance
        PayoutTarget gone = Enemy();
        gone.alive = false;
        CHECK(!KhanLands(true, gone));                      // the enemy died on the way
        PayoutTarget sapped = Enemy();
        sapped.breakableCrowdControl = true;
        CHECK(!KhanLands(true, sapped));                    // sapped meanwhile: the hit would break it
        CHECK(!KhanLands(true, PayoutTarget{}));            // not found again (despawned)
    }

    void TestBondOfStone()
    {
        std::uint32_t constexpr normal = 0x01;
        std::uint32_t constexpr critical = 0x02;
        CHECK(BondCountsHit(true, normal));
        CHECK(BondCountsHit(true, critical));
        CHECK(BondCountsHit(true, normal | 0x400));         // a partly absorbed hit still lands
        CHECK(!BondCountsHit(false, normal));               // a dead wearer counts nothing
        CHECK(!BondCountsHit(true, kProcHitDodge));         // a dodge is no hit
        CHECK(!BondCountsHit(true, kProcHitParry));
        CHECK(!BondCountsHit(true, 0x04));                  // PROC_HIT_MISS

        // the count: one a hit, at most the cap (G24 A: 10)
        std::int32_t count = 0;
        for (int i = 0; i < 25; ++i)
            count = NextBondCount(count, 10);
        CHECK(count == 10);
        CHECK(NextBondCount(0, 10) == 1);
        CHECK(NextBondCount(9, 10) == 10);
        CHECK(NextBondCount(10, 10) == 10);
        CHECK(NextBondCount(-3, 10) == 1);
        CHECK(NextBondCount(4, 0) == 0);                    // no cap in the data: nothing counts

        CHECK(BurstFires(1, true));
        CHECK(BurstFires(10, true));
        CHECK(!BurstFires(0, true));                        // a bond that took no hit stays quiet
        CHECK(!BurstFires(5, false));                       // the wearer left the map or instance

        CHECK(BurstDamage(25, 8) == 200);                   // a hit's damage times the count
        CHECK(BurstDamage(25, 1) == 25);
        CHECK(BurstDamage(25, 0) == 25);                    // never times 0
        CHECK(BurstDamage(25, -2) == 25);
        CHECK(BurstDamage(25, 10) == 250);
    }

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

    void TestBloomRolls()
    {
        CastStamp rolled;
        CastStamp const heal = Stamp(3, 2061, 1, 100);
        CHECK(BloomRolls(rolled, heal, Helpful(), Ally()));
        CHECK(!BloomRolls(rolled, heal, Helpful(), Ally()));            // the same cast: one roll
        CHECK(BloomRolls(rolled, Stamp(3, 2061, 2, 1600), Helpful(), Ally()));

        AllyTarget self = Ally();
        self.isWearer = true;
        self.groupMember = false;
        CastStamp selfRolled;
        CHECK(BloomRolls(selfRolled, Stamp(4, 2061, 1, 1), Helpful(), self));  // a heal on yourself counts

        // filters first: a Chain Heal whose first target is refused still rolls for a later one
        CastStamp chainRolled;
        CastStamp const chain = Stamp(5, 1064, 1, 9000);
        AllyTarget stranger = Ally();
        stranger.groupMember = false;
        CHECK(!BloomRolls(chainRolled, chain, Helpful(), stranger));
        CHECK(BloomRolls(chainRolled, chain, Helpful(), Ally()));
        CHECK(!BloomRolls(chainRolled, chain, Helpful(), Ally()));

        // the mutations
        CastStamp fresh;
        HelpfulCast selfOnly = Helpful();
        selfOnly.selfOnlySpell = true;
        CHECK(!BloomRolls(fresh, Stamp(6, 1, 1, 1), selfOnly, Ally()));        // a seal, a form, a mount
        HelpfulCast item = Helpful();
        item.cast.fromItem = true;
        CHECK(!BloomRolls(fresh, Stamp(6, 1, 1, 1), item, Ally()));            // an item's spell
        HelpfulCast other = Helpful();
        other.cast.actorIsWearer = false;
        CHECK(!BloomRolls(fresh, Stamp(6, 1, 1, 1), other, Ally()));
        AllyTarget pet = Ally();
        pet.player = false;
        CHECK(!BloomRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), pet));          // a pet or a guardian
        AllyTarget charmed = Ally();
        charmed.charmed = true;
        CHECK(!BloomRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), charmed));
        AllyTarget hostile = Ally();
        hostile.hostile = true;
        CHECK(!BloomRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), hostile));
        CHECK(!BloomRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), AllyTarget{}));
        CHECK(BloomRolls(fresh, Stamp(6, 1, 1, 1), Helpful(), Ally()));        // none of them spent the roll
    }

    void TestOneBloomPerWearer()
    {
        Place const dungeon{ 349, 7 };
        Place const otherInstance{ 349, 8 };
        BloomPlot plot;
        CHECK(!BloomTicks(plot, true, dungeon));            // nothing planted yet
        CHECK(!PlantBloom(plot, dungeon));                  // the first bloom replaces none
        CHECK(plot.planted && plot.plants == 1u);
        CHECK(BloomTicks(plot, true, dungeon));
        CHECK(PlantBloom(plot, dungeon));                   // a new proc moves the bloom: one per wearer
        CHECK(plot.plants == 2u);
        CHECK(BloomTicks(plot, true, dungeon));
        CHECK(!BloomTicks(plot, false, dungeon));           // the wearer out of world
        CHECK(!BloomTicks(plot, true, otherInstance));      // another instance: never heals elsewhere
        CHECK(!BloomTicks(plot, true, Place{ 1, 7 }));
        CHECK(PlantBloom(plot, otherInstance));             // planted anew there: it ticks there only
        CHECK(BloomTicks(plot, true, otherInstance));
        CHECK(!BloomTicks(plot, true, dungeon));
    }

    void TestBloomHealHolds()
    {
        CHECK(BloomHealHolds(Ally(), true));
        CHECK(!BloomHealHolds(Ally(), false));              // behind a wall from the spot
        AllyTarget self = Ally();
        self.isWearer = true;
        self.groupMember = false;
        CHECK(BloomHealHolds(self, true));                  // the wearer itself
        AllyTarget pet = Ally();
        pet.player = false;
        CHECK(!BloomHealHolds(pet, true));
        AllyTarget dead = Ally();
        dead.alive = false;
        CHECK(!BloomHealHolds(dead, true));
        AllyTarget charmed = Ally();
        charmed.charmed = true;
        CHECK(!BloomHealHolds(charmed, true));
        AllyTarget stranger = Ally();
        stranger.groupMember = false;
        CHECK(!BloomHealHolds(stranger, true));             // a player outside the group or raid
    }

    void TestGriefRolls()
    {
        CastStamp rolled;
        CastStamp const cleave = Stamp(7, 845, 1, 500);
        CHECK(GriefRolls(rolled, cleave, Own()));           // a cleave's first target: one stack
        CHECK(!GriefRolls(rolled, cleave, Own()));          // its second and third: none
        CHECK(!GriefRolls(rolled, cleave, Own()));
        CHECK(GriefRolls(rolled, Stamp(7, 845, 2, 3500), Own()));
        CastStamp swings;
        CHECK(GriefRolls(swings, CastStamp{}, Own()));      // every auto attack its own stack
        CHECK(GriefRolls(swings, CastStamp{}, Own()));

        CastStamp fresh;
        ProcCast item = Own();
        item.fromItem = true;
        CHECK(!GriefRolls(fresh, Stamp(7, 1, 1, 1), item));
        ProcCast other = Own();
        other.actorIsWearer = false;
        CHECK(!GriefRolls(fresh, Stamp(7, 1, 1, 1), other));
        ProcCast dead = Own();
        dead.wearerAlive = false;
        CHECK(!GriefRolls(fresh, Stamp(7, 1, 1, 1), dead));
        CHECK(GriefRolls(fresh, Stamp(7, 1, 1, 1), Own()));
    }
}

int main()
{
    TestIds();
    TestIsItemSpell();
    TestEnemyHitRolls();
    TestKhanTravel();
    TestBondOfStone();
    TestBloomRolls();
    TestOneBloomPerWearer();
    TestBloomHealHolds();
    TestGriefRolls();
    return Report("maraudon_hard_mode_items_test");
}
