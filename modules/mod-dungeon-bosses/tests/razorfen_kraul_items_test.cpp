// Host tests for RazorfenKraulItemsLogic.h (the Razorfen Kraul gear stage, RKG-FX): the ids sit in the
// `razorfen_kraul_items` reservation's list slice and clear the hard mode slice, the item spell copy pools and the
// build's `razorfen_kraul` block; BaseOf / IsItemSpell; the once-per-cast stamp (an area spell or a cleave rolls once,
// each auto attack is its own attempt); the payout rule (in combat, no breakable crowd control, never a player-side
// unit); the wearer's-own-cast rule of the Flask and the Tusk; the Draught's burn landing (never off the map instance,
// never on a dead wearer) and its tick.
#include "../src/RazorfenKraul/RazorfenKraulItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace RazorfenKraulItems;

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

    void TestIds()
    {
        CHECK(kSpellsRazorfenKraulItems.first == 218660u && kSpellsRazorfenKraulItems.last == 218759u);
        CHECK(kSpellsListEffects.first == 218660u && kSpellsListEffects.last == 218689u);
        CHECK(kSpellsListDeclared.first == 218660u && kSpellsListDeclared.last == 218665u);
        CHECK(kSpellsListEffects.last < 218690u);           // the hard mode items (RKG-HM) start there

        std::uint32_t expected = kSpellsListDeclared.first;
        for (std::uint32_t id : { SPELL_VOLATILE_FLASK, SPELL_VOLATILE_IGNITION, SPELL_RAMTUSKS_BROKEN_TUSK,
                 SPELL_RAMTUSKS_FURY, SPELL_BLOOD_OF_THE_BOAR_GOD, SPELL_BOAR_GODS_BURN })
        {
            CHECK(id == expected);                          // contiguous, in declaration order
            ++expected;
            CHECK(kSpellsListEffects.Contains(id));
            CHECK(kSpellsRazorfenKraulItems.Contains(id));
            CHECK(!(id >= 218690u && id <= 218719u));       // the hard mode slice
            CHECK(!(id >= 218720u && id <= 218759u));       // the reservation's spare
            CHECK(!(id >= 205410u && id <= 205599u));       // the item spell copy block
            CHECK(!(id >= 219000u && id <= 219399u));       // ... its second range
            CHECK(!(id >= 220000u && id <= 220399u));       // ... and its third (item_copies_2)
            CHECK(id < 220400u);                            // the dungeon build's `razorfen_kraul` spells start there
            CHECK(!(id >= 218560u && id <= 218659u));       // the Wailing Caverns gear
            CHECK(IsItemSpell(id));
            CHECK(BaseOf(id) == id);                        // a base spell stands for itself
        }
        CHECK(expected == 218666u);
        // the slice's own spare edges are never declared (the write run mints nothing there)
        CHECK(!IsItemSpell(218666u) && !IsItemSpell(218689u));
        // not ours: a declared hard mode spell of this gear and a live Wailing Caverns gear spell (never an id inside a
        // copy pool: the write run mints there)
        CHECK(!IsItemSpell(218690u));
        CHECK(!IsItemSpell(218560u));
        CHECK(BaseOf(218605u) == 0u);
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
            if (ours)                                       // only the scaled families carry copies
                CHECK(copy.base == SPELL_VOLATILE_FLASK || copy.base == SPELL_VOLATILE_IGNITION
                    || copy.base == SPELL_RAMTUSKS_BROKEN_TUSK || copy.base == SPELL_RAMTUSKS_FURY);
        }
    }

    void TestOneRollPerCast()
    {
        int spellA = 0;
        int spellB = 0;
        CastStamp rolled;
        CastStamp const first{ &spellA, 845u, 3, CastMoment(0, 1000) };     // Cleave
        CHECK(!SameCast(rolled, first));                    // nothing rolled yet
        rolled = first;
        CHECK(SameCast(rolled, first));                     // the same cleave's second target: no roll
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 845u, 4, CastMoment(0, 1000) }));    // the next cast count
        CHECK(!SameCast(rolled, CastStamp{ &spellB, 845u, 3, CastMoment(0, 1000) }));    // another Spell object
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 846u, 3, CastMoment(0, 1000) }));    // another spell id
        CHECK(!SameCast(rolled, CastStamp{ &spellA, 845u, 3, CastMoment(0, 1050) }));    // a later update
        // an auto attack has no spell: always its own attempt, even twice in one update
        CHECK(!SameCast(rolled, CastStamp{}));
        CHECK(!SameCast(CastStamp{}, CastStamp{}));
        // a traveling spell (a Fireball) keeps its launch moment for every target it reaches later
        CHECK(CastMoment(800, 1000) == 800u && CastMoment(0, 1000) == 1000u);
        rolled = CastStamp{ &spellA, 133u, 1, CastMoment(800, 1000) };
        CHECK(SameCast(rolled, CastStamp{ &spellA, 133u, 1, CastMoment(800, 1400) }));
    }

    void TestPayoutTarget()
    {
        CHECK(PayoutReaches(Enemy()));
        PayoutTarget t = Enemy();
        t.exists = false;
        CHECK(!PayoutReaches(t));                           // gone, or another map
        t = Enemy();
        t.alive = false;
        CHECK(!PayoutReaches(t));
        t = Enemy();
        t.attackable = false;
        CHECK(!PayoutReaches(t));                           // evading, a friend, a civilian
        t = Enemy();
        t.inCombat = false;
        CHECK(!PayoutReaches(t));                           // a bonus never pulls
        t = Enemy();
        t.breakableCrowdControl = true;
        CHECK(!PayoutReaches(t));                           // a sheep, a sap, a trap stays
        t = Enemy();
        t.playerSide = true;
        CHECK(!PayoutReaches(t));                           // a duel, a battleground, a mind-controlled player
        // mutation check: each field alone decides
        for (int field = 0; field < 6; ++field)
        {
            PayoutTarget m = Enemy();
            switch (field)
            {
                case 0: m.exists = false; break;
                case 1: m.alive = false; break;
                case 2: m.attackable = false; break;
                case 3: m.inCombat = false; break;
                case 4: m.breakableCrowdControl = true; break;
                default: m.playerSide = true; break;
            }
            CHECK(!PayoutReaches(m));
        }
    }

    void TestVolatileFlask()
    {
        CHECK(VolatileFlaskCounts(Own(), Enemy()));
        ProcCast c = Own();
        c.fromItem = true;
        CHECK(!VolatileFlaskCounts(c, Enemy()));            // a grenade or another item's spell
        c = Own();
        c.actorIsWearer = false;
        CHECK(!VolatileFlaskCounts(c, Enemy()));            // a pet's or another unit's spell
        c = Own();
        c.wearerAlive = false;
        CHECK(!VolatileFlaskCounts(c, Enemy()));
        PayoutTarget t = Enemy();
        t.inCombat = false;
        CHECK(!VolatileFlaskCounts(Own(), t));              // the payout rule decides the enemy
        t = Enemy();
        t.breakableCrowdControl = true;
        CHECK(!VolatileFlaskCounts(Own(), t));
    }

    void TestBrokenTusk()
    {
        CHECK(BrokenTuskCounts(Own()));
        ProcCast c = Own();
        c.fromItem = true;
        CHECK(!BrokenTuskCounts(c));
        c = Own();
        c.actorIsWearer = false;
        CHECK(!BrokenTuskCounts(c));
        c = Own();
        c.wearerAlive = false;
        CHECK(!BrokenTuskCounts(c));
    }

    void TestBurn()
    {
        BurnStart const start{ 47, 11 };
        BurnLanding now;
        now.wearerInWorld = true;
        now.wearerAlive = true;
        now.wearerMapId = 47;
        now.wearerInstanceId = 11;
        CHECK(BurnLands(start, now));
        now.wearerAlive = false;
        CHECK(!BurnLands(start, now));                      // died in the same update: nothing to burn
        now.wearerAlive = true;
        now.wearerInWorld = false;
        CHECK(!BurnLands(start, now));                      // logged out or between maps
        now.wearerInWorld = true;
        now.wearerMapId = 1;
        CHECK(!BurnLands(start, now));                      // hearthed out
        now.wearerMapId = 47;
        now.wearerInstanceId = 12;
        CHECK(!BurnLands(start, now));                      // another copy of the dungeon
        now.wearerInstanceId = 11;
        CHECK(BurnLands(start, now));

        // a tick: 2% of maximum health, rounded up as the engine does
        CHECK(BurnTickDamage(7000, 2) == 140u);
        CHECK(BurnTickDamage(7001, 2) == 141u);             // 140.02 rounds up
        CHECK(BurnTickDamage(1, 2) == 1u);                  // never 0 on a living wearer
        CHECK(BurnTickDamage(0, 2) == 0u);
        CHECK(BurnTickDamage(4000000000u, 2) == 80000000u); // no overflow on a huge pool
        // 15 sec at 3 sec: 5 ticks, 10% of maximum health with no haste (half the hard mode Vial's 20%)
        CHECK(BurnTicks(15000, 3000) == 5);
        CHECK(BurnTicks(15000, 3000) * 2 == 10);
        CHECK(BurnTicks(15000, 0) == 0 && BurnTicks(0, 3000) == 0);
        // it can kill a wearer nobody heals (G12 A): ten 10% ticks sum to the whole pool or more
        std::uint32_t total = 0;
        for (int i = 0; i < 10; ++i)
            total += BurnTickDamage(9999, 10);
        CHECK(total >= 9999u);
    }
}

int main()
{
    TestIds();
    TestCopies();
    TestOneRollPerCast();
    TestPayoutTarget();
    TestVolatileFlask();
    TestBrokenTusk();
    TestBurn();
    return Report("razorfen_kraul_items_test");
}
