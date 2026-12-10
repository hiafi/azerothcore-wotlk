// Host tests for HealerTrinketsLogic.h (healer trinket effects stage 1): the ids sit in their dungeons' item
// reservations, the once-per-cast stamp, the helpful spell rule, the ember's placement and burst, the vigil's save
// and the Reliquary's health cost (never below 1 health).
#include "../src/HealerTrinkets/HealerTrinketsLogic.h"
#include "check.h"
#include <cstdint>

using namespace HealerTrinkets;

namespace
{
    HelpfulCast Helpful()
    {
        HelpfulCast c;
        c.actorIsWearer = true;
        c.wearerAlive = true;
        c.targetExists = true;
        c.targetAlive = true;
        c.targetFriendly = true;
        return c;
    }

    EmberState Burstable()
    {
        EmberState s;
        s.allyAlive = true;
        s.belowThreshold = true;
        s.wearerFound = true;
        s.wearerAlive = true;
        return s;
    }

    void TestIds()
    {
        CHECK(SPELL_SHARD_OF_THE_BLOOD_FILLED_ORB >= 213500 && SPELL_ORBS_QUICKENING <= 213539);
        CHECK(SPELL_UNDYING_EMBER >= 206830 && SPELL_BURNT_OUT <= 206899);
        CHECK(SPELL_WHITEMANES_VIGIL >= 212000 && SPELL_VIGILS_MERCY <= 212099);
        CHECK(SPELL_MARTYRS_RELIQUARY >= 213800 && SPELL_MARTYRS_RELIQUARY <= 213839);
        // No copies for an id outside the generated table: the base id comes back.
        CHECK(ItemSpellCopies::Resolve(SPELL_MARTYRS_RELIQUARY, SPELL_MARTYRS_RELIQUARY) == SPELL_MARTYRS_RELIQUARY);
    }

    void TestCastStamp()
    {
        int a = 0;
        int b = 0;
        CastStamp const first{ &a, 2061, 1, 1000 };
        CHECK(SameCast(first, first));
        CHECK(!SameCast(first, CastStamp{ &b, 2061, 1, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, 2060, 1, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, 2061, 2, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, 2061, 1, 1100 }));
        CHECK(!SameCast(CastStamp{}, CastStamp{}));     // no spell: always its own attempt
        CHECK(CastMoment(0, 500) == 500);
        CHECK(CastMoment(400, 500) == 400);
    }

    void TestHelpful()
    {
        CHECK(IsHelpfulCast(Helpful()));
        HelpfulCast c = Helpful();
        c.actorIsWearer = false;
        CHECK(!IsHelpfulCast(c));
        c = Helpful();
        c.wearerAlive = false;
        CHECK(!IsHelpfulCast(c));
        c = Helpful();
        c.fromItem = true;
        CHECK(!IsHelpfulCast(c));
        c = Helpful();
        c.targetExists = false;
        CHECK(!IsHelpfulCast(c));
        c = Helpful();
        c.targetAlive = false;
        CHECK(!IsHelpfulCast(c));
        c = Helpful();
        c.targetFriendly = false;
        CHECK(!IsHelpfulCast(c));
    }

    void TestEmber()
    {
        CHECK(EmberPlaced(Helpful(), false));
        CHECK(!EmberPlaced(Helpful(), true));           // Burnt Out: no new embers
        HelpfulCast c = Helpful();
        c.fromItem = true;
        CHECK(!EmberPlaced(c, false));

        CHECK(EmberBursts(Burstable()));
        EmberState s = Burstable();
        s.allyAlive = false;
        CHECK(!EmberBursts(s));
        s = Burstable();
        s.belowThreshold = false;
        CHECK(!EmberBursts(s));
        s = Burstable();
        s.wearerFound = false;
        CHECK(!EmberBursts(s));
        s = Burstable();
        s.wearerAlive = false;
        CHECK(!EmberBursts(s));
        s = Burstable();
        s.wearerBurntOut = true;
        CHECK(!EmberBursts(s));
    }

    void TestVigil()
    {
        CHECK(VigilSaves(5000, 4000, false));
        CHECK(VigilSaves(4000, 4000, false));           // exactly lethal
        CHECK(!VigilSaves(3999, 4000, false));          // survives: passes untouched
        CHECK(!VigilSaves(5000, 4000, true));           // off the map's bounds
    }

    void TestReliquary()
    {
        CHECK(ReliquaryCost(10000, 10000, 10) == 1000);
        CHECK(ReliquaryCost(10000, 600, 10) == 599);    // never below 1 health
        CHECK(ReliquaryCost(10000, 1, 10) == 0);
        CHECK(ReliquaryCost(10000, 0, 10) == 0);
        CHECK(ReliquaryCost(10000, 5000, 0) == 0);
        CHECK(ReliquaryCost(4294967295u, 4294967295u, 10) == 429496729u);   // no overflow
    }
}

int main()
{
    TestIds();
    TestCastStamp();
    TestHelpful();
    TestEmber();
    TestVigil();
    TestReliquary();
    return Report("healer_trinkets_test");
}
