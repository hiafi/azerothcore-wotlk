// Host tests for DireMaulItemsLogic.h (the Dire Maul gear stage, DMG-FX1): the ids sit in the `dire_maul_items`
// reservation's list slice and clear the build's `dire_maul` block, BaseOf / IsItemSpell, the once-per-cast stamp,
// the payout rule (in combat, no breakable crowd control, never a player-side unit), the Collar's proc rule, the
// imp's target pick (the wearer's target first, else the proc's enemy, never one out of range), its stay rule and
// re-armed timer, the Mindtap mana power check and the Last Call charge rule (a heal with a cast time only).
#include "../src/DireMaul/DireMaulItemsLogic.h"
#include "check.h"
#include <cstdint>
#include <initializer_list>

using namespace DireMaulItems;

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

    ImpCandidate Candidate(PayoutTarget state, bool inRange = true)
    {
        ImpCandidate c;
        c.state = state;
        c.inRange = inRange;
        return c;
    }

    void TestIds()
    {
        CHECK(kSpellsDireMaulItems.first == 217040u && kSpellsDireMaulItems.last == 217159u);
        CHECK(kSpellsListEffects.first == 217040u && kSpellsListEffects.last == 217069u);
        CHECK(kSpellsListDeclared.first == 217040u && kSpellsListDeclared.last == 217052u);
        CHECK(kCreaturesDireMaulItems.first == 301355u && kCreaturesDireMaulItems.last == 301359u);
        CHECK(kSpellsListEffects.last < 217070u);        // SETS starts there
        CHECK(kSpellsDireMaulItems.last < 217160u);      // the build's `dire_maul` starts there
        CHECK(kCreaturesDireMaulItems.last < 301620u);
        CHECK(kCreaturesDireMaulItems.Contains(NPC_PIMGIBS_IMP));

        std::uint32_t expected = kSpellsListDeclared.first;
        for (std::uint32_t id : { SPELL_PIMGIBS_COLLAR, SPELL_PIMGIBS_IMP, SPELL_PIMGIBS_FIREBOLT,
            SPELL_MINDTAP_TALISMAN, SPELL_MINDTAP, SPELL_VIGILANCE, SPELL_KREEGS_BREW, SPELL_LAST_CALL,
            SPELL_COUNTERATTACK_LODESTONE, SPELL_COUNTERATTACK, SPELL_COUNTERATTACK_STRIKE, SPELL_RAZOR_GAUNTLETS,
            SPELL_RAZOR_THORNS })
        {
            CHECK(id == expected);
            CHECK(kSpellsListEffects.Contains(id));
            CHECK(BaseOf(id) == id);
            CHECK(IsItemSpell(id));
            ++expected;
        }
        CHECK(expected == kSpellsListDeclared.last + 1);

        // Not ours: the spare list ids, the set bonuses, the hard mode slice, an unminted copy pool id.
        for (std::uint32_t id : { 217053u, 217069u, 217070u, 217090u, 217159u, 217039u, 219399u, 205410u })
            CHECK(!IsItemSpell(id));

        // A minted copy of an item spell is ours (219181: Pimgib's Collar's normal copy of 217040).
        CHECK(IsItemSpell(219181u));
        CHECK(BaseOf(219181u) == SPELL_PIMGIBS_COLLAR);

        // Every generated copy whose base is ours resolves back to it.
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
        CastStamp const first{ &a, SPELL_PIMGIBS_FIREBOLT, 1, 1000 };
        CHECK(SameCast(first, first));
        CHECK(!SameCast(first, CastStamp{ &b, SPELL_PIMGIBS_FIREBOLT, 1, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, SPELL_MINDTAP, 1, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, SPELL_PIMGIBS_FIREBOLT, 2, 1000 }));
        CHECK(!SameCast(first, CastStamp{ &a, SPELL_PIMGIBS_FIREBOLT, 1, 1100 }));
        CHECK(!SameCast(CastStamp{}, CastStamp{}));             // no spell: every event is its own attempt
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

    void TestCollar()
    {
        CHECK(CollarCounts(true, true, false, Valid()));
        CHECK(!CollarCounts(false, true, false, Valid()));      // another unit's spell
        CHECK(!CollarCounts(true, false, false, Valid()));      // a dead wearer
        CHECK(!CollarCounts(true, true, true, Valid()));        // an item's spell (a grenade)
        PayoutTarget idle = Valid();
        idle.inCombat = false;
        CHECK(!CollarCounts(true, true, false, idle));
    }

    void TestImpPick()
    {
        PayoutTarget bad = Valid();
        bad.inCombat = false;
        CHECK(PickImpTarget(Candidate(Valid()), Candidate(Valid())) == ImpPick::Selected);
        CHECK(PickImpTarget(Candidate(bad), Candidate(Valid())) == ImpPick::Fallback);
        CHECK(PickImpTarget(Candidate(PayoutTarget{}), Candidate(Valid())) == ImpPick::Fallback);  // no target
        CHECK(PickImpTarget(Candidate(Valid(), false), Candidate(Valid())) == ImpPick::Fallback);  // out of range
        CHECK(PickImpTarget(Candidate(Valid(), false), Candidate(Valid(), false)) == ImpPick::None);
        CHECK(PickImpTarget(Candidate(bad), Candidate(bad)) == ImpPick::None);
        PayoutTarget friendly = Valid();
        friendly.attackable = false;
        CHECK(PickImpTarget(Candidate(friendly), Candidate(Valid())) == ImpPick::Fallback);  // a selected ally
        PayoutTarget player = Valid();
        player.playerSide = true;
        CHECK(PickImpTarget(Candidate(player), Candidate(PayoutTarget{})) == ImpPick::None);  // a duel: nothing

        CHECK(ImpStays(true, true));
        CHECK(!ImpStays(false, true));
        CHECK(!ImpStays(true, false));
        CHECK(ImpStayMs(10000) == 11000u);                      // a refresh re-arms the imp to the buff plus a tail
        CHECK(ImpStayMs(4000) == 5000u);
        CHECK(ImpStayMs(0) == kImpTailMs);
        CHECK(ImpStayMs(-1) == kImpTailMs);
        CHECK(kFireboltRange == 40.0f);
        CHECK(kImpFollowDistance > 0.0f && kImpFollowDistance <= 3.0f);
    }

    void TestMindtap()
    {
        CHECK(CostsMana(kPowerMana, 300, 0, false));
        CHECK(CostsMana(kPowerMana, 0, 12, false));             // a percent cost
        CHECK(!CostsMana(kPowerMana, 0, 0, false));             // a free spell
        CHECK(!CostsMana(1, 15, 0, false));                     // rage: REQ_MANA_COST alone would pass it
        CHECK(!CostsMana(3, 40, 0, false));                     // energy
        CHECK(!CostsMana(6, 20, 0, false));                     // runic power
        CHECK(!CostsMana(kPowerMana, 300, 0, true));            // an item's spell
    }

    void TestLastCall()
    {
        LastCallCast heal;
        heal.heals = true;
        heal.castTimeMs = 2500;
        CHECK(SpendsLastCallCharge(heal));
        LastCallCast c = heal;
        c.castTimeMs = 0;
        CHECK(!SpendsLastCallCharge(c));                        // an instant heal (or one a proc made instant)
        c = heal;
        c.heals = false;
        CHECK(!SpendsLastCallCharge(c));                        // a damage cast: hasted, spends nothing
        c = heal;
        c.channeled = true;
        CHECK(!SpendsLastCallCharge(c));
        c = heal;
        c.fromItem = true;
        CHECK(!SpendsLastCallCharge(c));
        c = heal;
        c.triggered = true;
        CHECK(!SpendsLastCallCharge(c));
        c = heal;
        c.castTimeMs = 1;
        CHECK(SpendsLastCallCharge(c));                         // any cast time at all
    }
}

int main()
{
    TestIds();
    TestCastStamp();
    TestPayout();
    TestCollar();
    TestImpPick();
    TestMindtap();
    TestLastCall();
    return Report("dire_maul_items_test");
}
