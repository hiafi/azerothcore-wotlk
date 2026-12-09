// Host tests for WailingCavernsHardModeItemsLogic.h (the Wailing Caverns gear stage, WCG-HM): the ids sit in the
// `wailing_caverns_items` reservation's hard mode slice and clear the list and set slices, the item spell copy ranges
// and the build's `wailing_caverns` block; IsItemSpell / BaseOf / TierIdsOf; the once-per-cast stamp; the payout rule;
// the burst picker and its sight gate; the fragment's fuse (the spot kept by value, the burst whatever became of the
// target or the wearer's health, never off the map instance) and its wait; the Maw's roll gate; Fed's stacking, refresh
// and percent.
#include "../src/WailingCaverns/WailingCavernsHardModeItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace WailingCavernsHardModeItems;

namespace
{
    void TestIds()
    {
        CHECK(kSpellsWailingCavernsItems.first == 218560u && kSpellsWailingCavernsItems.last == 218659u);
        CHECK(kSpellsHardMode.first == 218605u && kSpellsHardMode.last == 218634u);
        CHECK(kCreaturesWailingCavernsItems.first == 301360u && kCreaturesWailingCavernsItems.last == 301364u);
        CHECK(kDeclaredSpells.first == 218605u && kDeclaredSpells.last == 218611u);

        std::uint32_t expected = kSpellsHardMode.first;
        for (std::uint32_t id : { SPELL_FRAGMENT_OF_NIGHTMARE, SPELL_FRAGMENT_LOOK, SPELL_NIGHTMARE_BURST,
                 SPELL_DEVOURERS_MAW, SPELL_DEVOUR, SPELL_FED, SPELL_WAKING_LIGHT })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsHardMode.Contains(id));
            CHECK(kSpellsWailingCavernsItems.Contains(id));
            CHECK(!(id >= 218560u && id <= 218589u));       // FX's list effects
            CHECK(!(id >= 218590u && id <= 218604u));       // SETS' set bonuses
            CHECK(!(id >= 218635u && id <= 218659u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... and its second range
            CHECK(id < 219400u);                            // the dungeon build's `wailing_caverns` spells start there
            CHECK(!(id >= 218460u && id <= 218559u));       // Dire Maul's spares
            CHECK(IsDeclared(id));
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);                        // a base spell stands for itself
        }
        CHECK(expected == 218612u);
        CHECK(!IsDeclared(218604u) && !IsDeclared(218612u) && !IsDeclared(218634u) && !IsDeclared(218635u));
        CHECK(!IsItemSpell(218560u));                       // a list effect is not a hard mode item spell
        CHECK(!IsItemSpell(218590u));                       // nor a set bonus
    }

    void TestTierIds()
    {
        std::uint32_t ids[kMaxTiers] = {};
        std::size_t const count = TierIdsOf(SPELL_NIGHTMARE_BURST, ids, kMaxTiers);
        CHECK(count >= 1 && count <= kMaxTiers);            // the base, plus the copies the write run minted
        CHECK(ids[0] == SPELL_NIGHTMARE_BURST);
        for (std::size_t i = 1; i < count; ++i)
        {
            CHECK(BaseOf(ids[i]) == SPELL_NIGHTMARE_BURST);
            CHECK(IsItemSpell(ids[i]));
            CHECK(!IsDeclared(ids[i]));
        }
        std::uint32_t one[1] = {};
        CHECK(TierIdsOf(SPELL_FED, one, 1) == 1 && one[0] == SPELL_FED);   // the cap holds
        CHECK(TierIdsOf(SPELL_WAKING_LIGHT, ids, kMaxTiers) == 1);         // one spell for every tier: no copies
    }

    void TestOneRollPerCast()
    {
        int spellA = 0;
        int spellB = 0;
        CastStamp rolled;
        CastStamp const first{ &spellA, 49238u, 3, CastMoment(0, 1000) };
        CHECK(!SameCast(rolled, first));                    // nothing rolled yet
        rolled = first;
        CHECK(SameCast(rolled, first));                     // the same cast's second target: no roll
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 49238u, 4, CastMoment(0, 1000) }));  // the next cast count
        CHECK(!SameCast(rolled, CastStamp{ &spellB, 49238u, 3, CastMoment(0, 1000) }));  // another Spell object
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 49239u, 3, CastMoment(0, 1000) }));  // another spell id
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 49238u, 3, CastMoment(0, 1050) }));  // a later update
        CHECK(!SameCast(rolled, CastStamp{}));              // an auto attack: always its own attempt
        CHECK(!SameCast(CastStamp{}, CastStamp{}));
        // a traveling spell keeps its launch moment for every target it reaches later
        CHECK(CastMoment(800, 1000) == 800u && CastMoment(0, 1000) == 1000u);
        rolled = CastStamp{ &spellA, 116u, 1, CastMoment(800, 1000) };
        CHECK(SameCast(rolled, CastStamp{ &spellA, 116u, 1, CastMoment(800, 1400) }));
    }

    PayoutTarget Enemy()
    {
        PayoutTarget t;
        t.alive = true;
        t.attackable = true;
        t.inCombat = true;
        return t;
    }

    void TestPayoutTarget()
    {
        CHECK(PayoutReaches(Enemy()));
        PayoutTarget t = Enemy();
        t.alive = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.attackable = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.inCombat = false;
        CHECK(!PayoutReaches(t));                           // a bonus never pulls
        t = Enemy();
        t.breakableCrowdControl = true;
        CHECK(!PayoutReaches(t));                           // never breaks a sheep
        t = Enemy();
        t.playerSide = true;
        CHECK(!PayoutReaches(t));                           // PvE only
        CHECK(!PayoutReaches(PayoutTarget{}));
    }

    void TestBurstPicker()
    {
        CHECK(BurstHits(Enemy(), true));
        CHECK(!BurstHits(Enemy(), false));                  // behind a wall from the spot
        PayoutTarget t = Enemy();
        t.inCombat = false;
        CHECK(!BurstHits(t, true));                         // a pack beside the fight is never pulled
        t = Enemy();
        t.breakableCrowdControl = true;
        CHECK(!BurstHits(t, true));
        t = Enemy();
        t.playerSide = true;
        CHECK(!BurstHits(t, true));
        t = Enemy();
        t.alive = false;
        CHECK(!BurstHits(t, true));
        // mutation: a picker that ignored the sight would let this one through
        CHECK(BurstHits(Enemy(), true) != BurstHits(Enemy(), false));
    }

    void TestFragmentFuse()
    {
        FragmentFuse fuse;
        fuse.spot = FragmentSpot{ -120.5f, 210.25f, -80.0f };
        fuse.mapId = 43;
        fuse.instanceId = 7;

        FuseEnd end;
        end.wearerInWorld = true;
        end.wearerMapId = 43;
        end.wearerInstanceId = 7;
        end.wearerAlive = true;
        CHECK(FragmentBursts(fuse, end));
        end.wearerAlive = false;
        CHECK(FragmentBursts(fuse, end));                   // a dead wearer's fragment still bursts
        end.wearerInWorld = false;
        CHECK(!FragmentBursts(fuse, end));                  // logged out or between maps: nothing
        end.wearerInWorld = true;
        end.wearerMapId = 1;
        CHECK(!FragmentBursts(fuse, end));                  // hearthed out
        end.wearerMapId = 43;
        end.wearerInstanceId = 8;
        CHECK(!FragmentBursts(fuse, end));                  // another copy of the dungeon
        end.wearerInstanceId = 7;
        CHECK(FragmentBursts(fuse, end));

        // The spot is kept by value: whatever the target does after the proc (it walks off, dies, despawns), the
        // fuse holds where it stood. Nothing in the rule reads the target.
        FragmentFuse const kept = fuse;
        FragmentSpot moved = fuse.spot;
        moved.x += 15.0f;
        CHECK(kept.spot.x == -120.5f && kept.spot.y == 210.25f && kept.spot.z == -80.0f);
        CHECK(moved.x != kept.spot.x);
        CHECK(FragmentBursts(kept, end));

        // the wait: the look's duration, the doc's 3 sec when the look has none
        CHECK(FragmentWaitMs(3000) == 3000);
        CHECK(FragmentWaitMs(4500) == 4500);
        CHECK(FragmentWaitMs(0) == kFragmentFallbackWaitMs && kFragmentFallbackWaitMs == 3000);
        CHECK(FragmentWaitMs(-1) == 3000);                  // an infinite look never stalls the burst
    }

    void TestDevourRoll()
    {
        DevourRoll roll;
        roll.hasVictim = true;
        roll.wearerAlive = true;
        CHECK(DevourMayRoll(roll));
        roll.victimPlayerSide = true;
        CHECK(!DevourMayRoll(roll));                        // no Fed in duels
        roll.victimPlayerSide = false;
        roll.wearerAlive = false;
        CHECK(!DevourMayRoll(roll));
        roll.wearerAlive = true;
        roll.victimIsWearer = true;
        CHECK(!DevourMayRoll(roll));
        roll.victimIsWearer = false;
        roll.hasVictim = false;
        CHECK(!DevourMayRoll(roll));
    }

    void TestFed()
    {
        // each Devour adds a stack up to the cap of 3; at 3 it stays 3 and refreshes
        std::uint8_t stacks = 0;
        stacks = FedStacksAfterDevour(stacks, 3);
        CHECK(stacks == 1);
        stacks = FedStacksAfterDevour(stacks, 3);
        CHECK(stacks == 2);
        stacks = FedStacksAfterDevour(stacks, 3);
        CHECK(stacks == 3);
        stacks = FedStacksAfterDevour(stacks, 3);
        CHECK(stacks == 3);                                 // the cap holds
        for (std::uint8_t s : { std::uint8_t(0), std::uint8_t(1), std::uint8_t(2), std::uint8_t(3) })
            CHECK(FedRefreshesOnDevour(s, 3));              // every Devour refreshes the 10 sec, at the cap too
        CHECK(FedStacksAfterDevour(0, 0) == 1);             // no CumulativeAura: one stack
        CHECK(FedStacksAfterDevour(1, 0) == 1);
        CHECK(FedStacksAfterDevour(5, 3) == 3);             // a stack set above the cap by hand falls to it
        // the percent: 2% a stack, 6% at the cap, the same on every tier (G9 A)
        CHECK(FedDamagePct(0, 2) == 0);
        CHECK(FedDamagePct(1, 2) == 2);
        CHECK(FedDamagePct(3, 2) == 6);
        CHECK(FedDamagePct(FedStacksAfterDevour(3, 3), 2) == 6);
    }
}

int main()
{
    TestIds();
    TestTierIds();
    TestOneRollPerCast();
    TestPayoutTarget();
    TestBurstPicker();
    TestFragmentFuse();
    TestDevourRoll();
    TestFed();
    return Report("wailing_caverns_hard_mode_items_test");
}
