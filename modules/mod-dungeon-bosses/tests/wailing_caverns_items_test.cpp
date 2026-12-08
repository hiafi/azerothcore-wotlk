// Host tests for WailingCavernsItemsLogic.h (the Wailing Caverns gear stage, WCG-FX): the ids sit in the
// `wailing_caverns_items` reservation's list slice and clear the build's `wailing_caverns` block, BaseOf / IsItemSpell,
// the once-per-cast stamp, the payout rule (in combat, no breakable crowd control, never a player-side unit), the
// damage and heal cast checks (a damage or heal over time's application counts, a buff does not), the four proc rules,
// the Collar's refusal, Ripclaw's spot, leap and strike timing (on landing, at most 1 sec) and its strike rule.
#include "../src/WailingCaverns/WailingCavernsItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace WailingCavernsItems;

namespace
{
    PayoutTarget Valid()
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

    CastEffects Direct()
    {
        CastEffects e;
        e.directDamage = true;
        return e;
    }

    CastEffects Heal()
    {
        CastEffects e;
        e.directHeal = true;
        return e;
    }

    void TestIds()
    {
        CHECK(kSpellsWailingCavernsItems.first == 218560u && kSpellsWailingCavernsItems.last == 218659u);
        CHECK(kSpellsListEffects.first == 218560u && kSpellsListEffects.last == 218589u);
        CHECK(kSpellsListDeclared.first == 218560u && kSpellsListDeclared.last == 218570u);
        CHECK(kCreaturesWailingCavernsItems.first == 301360u && kCreaturesWailingCavernsItems.last == 301364u);
        CHECK(kSpellsListEffects.last < 218590u);           // SETS starts there
        CHECK(kSpellsWailingCavernsItems.last < 219400u);   // the build's `wailing_caverns` starts there
        CHECK(kCreaturesWailingCavernsItems.last < 301750u);
        CHECK(kCreaturesWailingCavernsItems.Contains(NPC_RIPCLAW));

        std::uint32_t expected = kSpellsListDeclared.first;
        for (std::uint32_t id : { SPELL_PYTHASS_LIGHTNING_ROD, SPELL_CALLED_LIGHTNING, SPELL_STINGING_VIPER,
            SPELL_STINGING_VENOM, SPELL_THUNDEROUS_BELLOW, SPELL_CALL_RIPCLAW, SPELL_RIPCLAWS_POUNCE, SPELL_VENOMSTRIKE,
            SPELL_VENOM_SHOT, SPELL_NARALEXS_DREAMCATCHER, SPELL_PLEASANT_DREAM })
        {
            CHECK(id == expected);
            CHECK(kSpellsListEffects.Contains(id));
            CHECK(BaseOf(id) == id);
            CHECK(IsItemSpell(id));
            ++expected;
        }
        CHECK(expected == kSpellsListDeclared.last + 1);

        // Not ours: the spare list ids, the set bonuses, the hard mode slice, Dire Maul's, the copy pool's ranges.
        for (std::uint32_t id : { 218571u, 218589u, 218590u, 218605u, 218659u, 218559u, 217040u, 219268u, 205410u })
            CHECK(!IsItemSpell(id));

        // Every generated copy whose base is ours resolves back to it (none until the write run; the loop runs on the
        // real table).
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
        {
            CHECK(!kSpellsListEffects.Contains(copy.copy));     // copies never mint from the reservation
            if (kSpellsListDeclared.Contains(copy.base))
                CHECK(BaseOf(copy.copy) == copy.base);
        }
    }

    void TestCastStamp()
    {
        int a = 0;
        int b = 0;
        CastStamp const first{ &a, SPELL_CALLED_LIGHTNING, 1, 1000 };
        CHECK(SameCast(first, first));                          // a second target of the same cast
        CHECK(!SameCast(first, CastStamp{ &b, SPELL_CALLED_LIGHTNING, 1, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, SPELL_VENOM_SHOT, 1, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, SPELL_CALLED_LIGHTNING, 2, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, SPELL_CALLED_LIGHTNING, 1, 1100 }));    // a reused address, later
        CHECK(!SameCast(CastStamp{}, CastStamp{}));             // no spell (an auto attack): its own attempt
        CHECK(CastMoment(500, 900) == 500u);
        CHECK(CastMoment(0, 900) == 900u);
    }

    void TestPayout()
    {
        CHECK(PayoutReaches(Valid()));
        PayoutTarget t = Valid();
        t.exists = false;
        CHECK(!PayoutReaches(t));
        t = Valid();
        t.alive = false;
        CHECK(!PayoutReaches(t));
        t = Valid();
        t.attackable = false;
        CHECK(!PayoutReaches(t));
        t = Valid();
        t.inCombat = false;
        CHECK(!PayoutReaches(t));                               // never pulls
        t = Valid();
        t.breakableCrowdControl = true;
        CHECK(!PayoutReaches(t));                               // never breaks a sheep
        t = Valid();
        t.playerSide = true;
        CHECK(!PayoutReaches(t));                               // never a player, pet or charmed unit
    }

    void TestCastChecks()
    {
        CHECK(IsDamagingCast(Direct()));
        CastEffects dot;
        dot.periodicDamage = true;
        CHECK(IsDamagingCast(dot));                             // a damage over time's application
        CHECK(!IsDamagingCast(CastEffects{}));                  // a curse with no damage, a sheep
        CHECK(!IsDamagingCast(Heal()));

        CHECK(IsHealCast(Heal()));
        CastEffects hot;
        hot.periodicHeal = true;
        CHECK(IsHealCast(hot));                                 // a heal over time's application
        CHECK(!IsHealCast(CastEffects{}));                      // a buff or a shield
        CHECK(!IsHealCast(Direct()));

        CHECK(WearersOwnCast(Own()));
        ProcCast c = Own();
        c.actorIsWearer = false;
        CHECK(!WearersOwnCast(c));                              // another unit's spell
        c = Own();
        c.wearerAlive = false;
        CHECK(!WearersOwnCast(c));
        c = Own();
        c.fromItem = true;
        CHECK(!WearersOwnCast(c));                              // an item's spell (a grenade, a Use)
    }

    void TestLightningRod()
    {
        CHECK(LightningRodCounts(Own(), Direct(), Valid()));
        CastEffects dot;
        dot.periodicDamage = true;
        CHECK(LightningRodCounts(Own(), dot, Valid()));
        CHECK(!LightningRodCounts(Own(), CastEffects{}, Valid()));
        ProcCast item = Own();
        item.fromItem = true;
        CHECK(!LightningRodCounts(item, Direct(), Valid()));
        PayoutTarget idle = Valid();
        idle.inCombat = false;
        CHECK(!LightningRodCounts(Own(), Direct(), idle));
        PayoutTarget sheep = Valid();
        sheep.breakableCrowdControl = true;
        CHECK(!LightningRodCounts(Own(), Direct(), sheep));
        PayoutTarget duel = Valid();
        duel.playerSide = true;
        CHECK(!LightningRodCounts(Own(), Direct(), duel));
    }

    void TestWeaponProcs()
    {
        CHECK(WeaponProcCounts(Own(), Valid()));                // an auto attack: no spell, not an item's
        ProcCast other = Own();
        other.actorIsWearer = false;
        CHECK(!WeaponProcCounts(other, Valid()));
        PayoutTarget idle = Valid();
        idle.inCombat = false;
        CHECK(!WeaponProcCounts(Own(), idle));
        PayoutTarget dead = Valid();
        dead.alive = false;
        CHECK(!WeaponProcCounts(Own(), dead));
        PayoutTarget pet = Valid();
        pet.playerSide = true;
        CHECK(!WeaponProcCounts(Own(), pet));
    }

    void TestDreamcatcher()
    {
        CHECK(DreamcatcherCounts(Own(), Heal(), true));
        CastEffects hot;
        hot.periodicHeal = true;
        CHECK(DreamcatcherCounts(Own(), hot, true));            // a heal over time's application rolls
        CHECK(!DreamcatcherCounts(Own(), CastEffects{}, true)); // a buff does not
        CHECK(!DreamcatcherCounts(Own(), Direct(), true));      // a damage spell does not
        CHECK(!DreamcatcherCounts(Own(), Heal(), false));       // a target that died
        ProcCast item = Own();
        item.fromItem = true;
        CHECK(!DreamcatcherCounts(item, Heal(), true));         // a potion, a Use
        ProcCast other = Own();
        other.actorIsWearer = false;
        CHECK(!DreamcatcherCounts(other, Heal(), true));
    }

    void TestCollar()
    {
        CHECK(CollarAccepts(Valid()));
        CHECK(!CollarAccepts(PayoutTarget{}));                  // no target
        PayoutTarget idle = Valid();
        idle.inCombat = false;
        CHECK(!CollarAccepts(idle));                            // refused: not in combat
        PayoutTarget sheep = Valid();
        sheep.breakableCrowdControl = true;
        CHECK(!CollarAccepts(sheep));
        PayoutTarget friendly = Valid();
        friendly.attackable = false;
        CHECK(!CollarAccepts(friendly));
        PayoutTarget player = Valid();
        player.playerSide = true;
        CHECK(!CollarAccepts(player));

        // The spot and the leap.
        CHECK(kRipclawSpawnDistance > 0.0f && kRipclawSpawnDistance <= 3.0f);
        CHECK(kRipclawSpawnAngle < 0.0f && kRipclawSpawnAngle > -3.1416f);
        CHECK(RipclawLeapMs(0.0f) == 0u);
        CHECK(RipclawLeapMs(-1.0f) == 0u);
        CHECK(RipclawLeapMs(15.0f) == 500u);
        CHECK(RipclawLeapMs(30.0f) == 1000u);
        CHECK(RipclawLeapMs(45.0f) == 1500u);

        // On landing, at most 1 sec, never sooner than the next update.
        CHECK(RipclawStrikeMs(RipclawLeapMs(15.0f)) == 500u);
        CHECK(RipclawStrikeMs(RipclawLeapMs(45.0f)) == kRipclawStrikeMaxMs);
        CHECK(RipclawStrikeMs(0) == kRipclawStrikeMinMs);
        CHECK(RipclawStrikeMs(kRipclawStrikeMaxMs) == 1000u);
        CHECK(RipclawStrikeMs(kRipclawStrikeMaxMs + 1) == 1000u);
        for (std::uint32_t leap : { 0u, 50u, 100u, 333u, 999u, 1000u, 1001u, 60000u })
        {
            std::uint32_t const strike = RipclawStrikeMs(leap);
            CHECK(strike >= kRipclawStrikeMinMs && strike <= kRipclawStrikeMaxMs);
            CHECK(RipclawStayMs(strike) == strike + 2000u);     // Ripclaw leaves 2 sec after the strike
        }

        // The strike at its moment.
        CHECK(RipclawStrikes(true, Valid(), true));
        CHECK(!RipclawStrikes(false, Valid(), true));           // the wearer died
        CHECK(!RipclawStrikes(true, Valid(), false));           // no sight from where Ripclaw landed
        PayoutTarget dead = Valid();
        dead.alive = false;
        CHECK(!RipclawStrikes(true, dead, true));               // the target died during the leap
        PayoutTarget gone = Valid();
        gone.exists = false;
        CHECK(!RipclawStrikes(true, gone, true));               // left the map
        PayoutTarget sheeped = Valid();
        sheeped.breakableCrowdControl = true;
        CHECK(!RipclawStrikes(true, sheeped, true));            // sheeped during the leap
    }
}

int main()
{
    TestIds();
    TestCastStamp();
    TestPayout();
    TestCastChecks();
    TestLightningRod();
    TestWeaponProcs();
    TestDreamcatcher();
    TestCollar();
    return Report("wailing_caverns_items_test");
}
