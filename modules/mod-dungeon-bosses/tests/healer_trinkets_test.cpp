// Host tests for HealerTrinketsLogic.h (healer trinket effects stage 1): the ids sit in their dungeons' item
// reservations, the once-per-cast stamp, the helpful spell rule, the ember's placement and burst, the vigil's save
// (only the lethal part, other absorbs first), the self-only spell test and the Reliquary's health cost (never below
// 1 health).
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
        // Only the lethal part: the ally is left at 1 health.
        CHECK(VigilAbsorb(5000, 0, 4000, false) == 1001);
        CHECK(VigilAbsorb(4000, 0, 4000, false) == 1);  // exactly lethal
        CHECK(VigilAbsorb(3999, 0, 4000, false) == 0);  // survives: passes untouched
        CHECK(VigilAbsorb(5000, 0, 4000, true) == 0);   // off the map's bounds
        // Other absorbs come first (review finding 1).
        CHECK(VigilAbsorb(5000, 2000, 4000, false) == 0);   // the shield stops it: the vigil stays
        CHECK(VigilAbsorb(5000, 5000, 4000, false) == 0);
        CHECK(VigilAbsorb(5000, 500, 4000, false) == 501);  // 4,499 gets through the shield: 1 health left
        CHECK(VigilAbsorb(5000, 0, 1, false) == 5000);
        CHECK(VigilAbsorb(5000, 0, 0, false) == 0);
    }

    void TestSelfOnly()
    {
        auto const effect = [](std::uint32_t a, std::uint32_t b)
        {
            EffectTargets e;
            e.present = true;
            e.targetA = a;
            e.targetB = b;
            return e;
        };
        std::uint32_t const unitTargetAlly = 21;    // TARGET_UNIT_TARGET_ALLY
        std::uint32_t const casterAreaParty = 20;   // TARGET_UNIT_CASTER_AREA_PARTY
        // A seal, a form, a self buff: caster only.
        CHECK(IsSelfOnlySpell({ effect(kTargetUnitCaster, kTargetNone), EffectTargets{}, EffectTargets{} }));
        CHECK(IsSelfOnlySpell({ effect(kTargetUnitCaster, kTargetNone), effect(kTargetNone, kTargetNone),
            EffectTargets{} }));
        // A single target heal, also when cast on yourself.
        CHECK(!IsSelfOnlySpell({ effect(unitTargetAlly, kTargetNone), EffectTargets{}, EffectTargets{} }));
        // A party heal around the caster; one effect reaching others is enough.
        CHECK(!IsSelfOnlySpell({ effect(kTargetUnitCaster, kTargetNone), effect(casterAreaParty, kTargetNone),
            EffectTargets{} }));
        CHECK(!IsSelfOnlySpell({ effect(kTargetUnitCaster, casterAreaParty), EffectTargets{}, EffectTargets{} }));
        // No effect at all: not a self-only spell.
        CHECK(!IsSelfOnlySpell({ EffectTargets{}, EffectTargets{}, EffectTargets{} }));

        HelpfulCast c = Helpful();
        c.selfOnlySpell = true;
        CHECK(!IsHelpfulCast(c));
        CHECK(!EmberPlaced(c, false));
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
    TestSelfOnly();
    TestReliquary();
    return Report("healer_trinkets_test");
}
