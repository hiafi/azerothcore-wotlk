// Host tests for WailingCavernsSetLogic.h (dungeon sets, Embrace of the Viper, stock ItemSet 162 restated): the ids
// sit in the SETS slice of the `wailing_caverns_items` reservation, clear of the other sets' slices and of the gear's
// FX and hard mode slices; Viper's Bite listens to landed melee and ranged hits and never to periodic ticks; Embrace
// of the Viper is no proc and is granted only by the Bite's application or reapplication (AURA_EFFECT_HANDLE_REAL or
// REAPPLY), never by a tick or an amount change (user ruling 2026-12-08, G2 B amended); the haste lasts the applied
// Bite's full duration and ticks never extend it; the engine's Proc Chance scaling; the once-per-cast guard.
#include "../src/DungeonSets/WailingCavernsSetLogic.h"
#include "../src/DungeonSets/DireMaulSetLogic.h"
#include "../src/DungeonSets/HauntedSetLogic.h"
#include "../src/DungeonSets/MoltenSetLogic.h"
#include "../src/DungeonSets/ZealotSetLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

using namespace WailingCavernsSet;

namespace
{
    std::uint32_t constexpr kAllSpells[] = {
        SPELL_VIPERS_BITE, SPELL_VIPERS_BITE_DOT, SPELL_EMBRACE_OF_THE_VIPER, SPELL_EMBRACE_OF_THE_VIPER_HASTE,
    };

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.001f;
    }

    void TestIds()
    {
        std::set<std::uint32_t> seen;
        for (std::uint32_t id : kAllSpells)
        {
            CHECK(kSpellsWailingCavernsSet.Contains(id));
            CHECK(!DireMaulSet::kSpellsDireMaulSet.Contains(id));
            CHECK(!HauntedSet::kSpellsHauntedSet.Contains(id));
            CHECK(!MoltenSet::kSpellsMoltenSet.Contains(id));
            CHECK(!ZealotSet::kSpellsZealotSet.Contains(id));
            // The gear's other slices (HANDOFF section 5): FX 218560-218589, hard mode 218605-218634.
            CHECK(id > 218589 && id < 218605);
            CHECK(seen.insert(id).second);
        }
        CHECK(seen.size() == 4);
        CHECK(kSpellsWailingCavernsSet.first == 218590 && kSpellsWailingCavernsSet.last == 218604);
        CHECK(SPELL_VIPERS_BITE == 218590 && SPELL_VIPERS_BITE_DOT == 218591);
        CHECK(SPELL_EMBRACE_OF_THE_VIPER == 218592 && SPELL_EMBRACE_OF_THE_VIPER_HASTE == 218593);
        CHECK(!kSpellsWailingCavernsSet.Contains(218589) && !kSpellsWailingCavernsSet.Contains(218605));
    }

    void TestProcFlags()
    {
        // Viper's Bite: melee and ranged auto attacks and melee- and ranged-class abilities.
        CHECK(kVipersBiteProcFlags == (0x4u | 0x10u | 0x40u | 0x100u));
        CHECK(kVipersBiteProcFlags & kProcDoneMeleeAutoAttack);
        CHECK(kVipersBiteProcFlags & kProcDoneSpellMeleeDmgClass);
        CHECK(kVipersBiteProcFlags & kProcDoneRangedAutoAttack);
        CHECK(kVipersBiteProcFlags & kProcDoneSpellRangedDmgClass);
        // Never a periodic tick: the Bite's own ticks cannot roll another Bite.
        CHECK(!(kVipersBiteProcFlags & kProcDonePeriodic));
        // Embrace of the Viper listens to nothing, so no proc event (a Bite tick included) can grant or refresh it.
        CHECK(kEmbraceProcFlags == 0);
        CHECK(!(kEmbraceProcFlags & kProcDonePeriodic));
    }

    void TestEmbraceTrigger()
    {
        // The registered mask is exactly the application and the reapplication.
        CHECK(kEmbraceHandleMask == (kHandleReal | kHandleReapply));
        // A new Bite on a target (the aura's first application).
        CHECK(GrantsEmbrace(kHandleReal));
        // The same wearer's new Bite refreshing the old one: Aura::SetStackAmount reapplies the effect with REAPPLY,
        // CHANGE_AMOUNT joining it when the wearer's attack power moved since the last Bite.
        CHECK(GrantsEmbrace(kHandleReapply));
        CHECK(GrantsEmbrace(kHandleChangeAmount | kHandleReapply));
        // Not an application: an amount recalculation alone, a client resend, a stat or skill pass.
        CHECK(!GrantsEmbrace(kHandleChangeAmount));
        CHECK(!GrantsEmbrace(kHandleSendForClient));
        CHECK(!GrantsEmbrace(kHandleStat));
        CHECK(!GrantsEmbrace(kHandleSkill));
        // A periodic tick calls no apply handler at all (no mode).
        CHECK(!GrantsEmbrace(0));
    }

    void TestEmbraceDuration()
    {
        // The applied Bite's full duration.
        CHECK(EmbraceDurationMs(6000, 0) == 6000);
        // A Bite another effect lengthened (Haunted Lingering Death: periodic auras 10% longer).
        CHECK(EmbraceDurationMs(6600, 0) == 6600);
        // A refresh never shortens what an earlier Bite left.
        CHECK(EmbraceDurationMs(6000, 2500) == 6000);
        CHECK(EmbraceDurationMs(6000, 6400) == 6400);
        // No positive Bite duration: nothing granted.
        CHECK(EmbraceDurationMs(0, 3000) == 0);
        CHECK(EmbraceDurationMs(-1, 0) == 0);
    }

    // A timeline of one wearer's Bites, driven the way the engine drives the hooks: each event carries the handle mode
    // the Bite's apply hook would see (0 for a tick, which reaches no apply handler). The haste is up while now < its
    // expiry; only granting events move the expiry.
    struct BiteEvent
    {
        std::int32_t timeMs;
        std::uint8_t mode;
        std::int32_t biteMaxDurationMs;
    };

    std::int32_t ExpiryAfter(std::vector<BiteEvent> const& events)
    {
        std::int32_t expiry = 0;
        for (BiteEvent const& event : events)
        {
            if (!GrantsEmbrace(event.mode))
                continue;
            std::int32_t const remaining = expiry > event.timeMs ? expiry - event.timeMs : 0;
            std::int32_t const duration = EmbraceDurationMs(event.biteMaxDurationMs, remaining);
            if (duration)
                expiry = event.timeMs + duration;
        }
        return expiry;
    }

    void TestEmbraceTimeline()
    {
        std::uint8_t constexpr kTick = 0;
        // One Bite at 0: its ticks at 2, 4 and 6 s never extend the haste, which ends with the Bite at 6 s.
        CHECK(ExpiryAfter({ { 0, kHandleReal, 6000 }, { 2000, kTick, 6000 }, { 4000, kTick, 6000 },
            { 6000, kTick, 6000 } }) == 6000);
        // Ticks that also recalculated the amount (attack power changed) still do not count.
        CHECK(ExpiryAfter({ { 0, kHandleReal, 6000 }, { 2000, kHandleChangeAmount, 6000 } }) == 6000);
        // A reapplication at 5 s (the same wearer's next Bite on the same target): the haste runs to 11 s.
        CHECK(ExpiryAfter({ { 0, kHandleReal, 6000 }, { 2000, kTick, 6000 }, { 4000, kTick, 6000 },
            { 5000, kHandleReapply, 6000 }, { 7000, kTick, 6000 } }) == 11000);
        // A Bite on a second target at 3 s refreshes it too: it stays up while Bites keep landing.
        CHECK(ExpiryAfter({ { 0, kHandleReal, 6000 }, { 3000, kHandleReal, 6000 } }) == 9000);
        // A Bite after the haste ran out starts it again from that Bite.
        CHECK(ExpiryAfter({ { 0, kHandleReal, 6000 }, { 2000, kTick, 6000 }, { 9000, kHandleReal, 6000 } }) == 15000);
        // No application at all: ticks alone never grant it.
        CHECK(ExpiryAfter({ { 2000, kTick, 6000 }, { 4000, kTick, 6000 } }) == 0);
    }

    void TestProcChance()
    {
        // Aura::CalcProcChance: the spell_proc chance (20%) times (1 + Proc Chance / 100); a set bonus has no item.
        CHECK(Near(ProcChancePct(20.0f, 0.0f), 20.0f));
        CHECK(Near(ProcChancePct(20.0f, 25.0f), 25.0f));
        CHECK(Near(ProcChancePct(20.0f, -10.0f), 20.0f));
    }

    void TestCastGuard()
    {
        CastGuard guard;
        // Auto attacks (no spell) always count.
        CHECK(guard.First(CastEvent{ 0, 0, 100, 0, 7, false }));
        CHECK(guard.First(CastEvent{ 0, 0, 100, 0, 7, false }));
        // A targeted ability counts only its hit on its own target (a cleave's second target rolls nothing).
        CHECK(guard.First(CastEvent{ 11, 845, 200, 7, 7, false }));
        CHECK(!guard.First(CastEvent{ 11, 845, 200, 7, 8, false }));
        // An untargeted cast (an area ability) counts its first hit only.
        CHECK(guard.First(CastEvent{ 12, 1680, 300, 0, 7, false }));
        CHECK(!guard.First(CastEvent{ 12, 1680, 300, 0, 8, false }));
        CHECK(!guard.First(CastEvent{ 12, 1680, 300, 0, 9, false }));
        // The next cast of the same spell (a new Spell object or a later millisecond) rolls again.
        CHECK(guard.First(CastEvent{ 13, 1680, 300, 0, 7, false }));
        CHECK(guard.First(CastEvent{ 13, 1680, 1800, 0, 7, false }));
    }
}

int main()
{
    TestIds();
    TestProcFlags();
    TestEmbraceTrigger();
    TestEmbraceDuration();
    TestEmbraceTimeline();
    TestProcChance();
    TestCastGuard();
    return Report("wailing_caverns_set_bonuses_test");
}
