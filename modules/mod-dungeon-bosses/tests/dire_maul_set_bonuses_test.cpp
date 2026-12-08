// Host tests for DireMaulSetLogic.h (dungeon sets, the Dire Maul jewelry sets): the ids sit in the SETS slice of the
// `dire_maul_items` reservation, five per set with the 2 piece at +0, clear of the Haunted, Molten and Zealot's
// slices; Eye of the Demon's 35% crossing and its lockout; the shield's share of maximum health; Emerald Tempest's
// line before the heal (overhealing excluded, players only, a wearer with mana); Vigor of the Ogre King's strike pick;
// the engine's Proc Chance scaling of a set bonus chance; the once-per-cast guard.
#include "../src/DungeonSets/DireMaulSetLogic.h"
#include "../src/DungeonSets/HauntedSetLogic.h"
#include "../src/DungeonSets/MoltenSetLogic.h"
#include "../src/DungeonSets/ZealotSetLogic.h"
#include "check.h"
#include <cstdint>
#include <set>

using namespace DireMaulSet;

namespace
{
    std::uint32_t constexpr kAllSpells[] = {
        SPELL_EYE_OF_THE_DEMON, SPELL_EYE_OF_THE_DEMON_SHIELD, SPELL_CLOSED_EYE,
        SPELL_EMERALD_TEMPEST, SPELL_EMERALD_TEMPEST_MANA,
        SPELL_ELDER_MAGUS_GUILE, SPELL_ELDER_MAGUS_GUILE_HASTE,
        SPELL_VIGOR_OF_THE_OGRE_KING, SPELL_VIGOR_STRIKE, SPELL_VIGOR_STRIKE_RANGED,
    };

    void TestIds()
    {
        std::set<std::uint32_t> seen;
        for (std::uint32_t id : kAllSpells)
        {
            CHECK(kSpellsDireMaulSet.Contains(id));
            CHECK(!HauntedSet::kSpellsHauntedSet.Contains(id));
            CHECK(!MoltenSet::kSpellsMoltenSet.Contains(id));
            CHECK(!ZealotSet::kSpellsZealotSet.Contains(id));
            CHECK(seen.insert(id).second);
        }
        CHECK(seen.size() == 10);
        CHECK(kSpellsDireMaulSet.first == 217070 && kSpellsDireMaulSet.last == 217089);
        // Five per set, the 2 piece at +0, in ItemSet order 1014-1017.
        CHECK(SPELL_EYE_OF_THE_DEMON == 217070);
        CHECK(SPELL_EMERALD_TEMPEST == 217075);
        CHECK(SPELL_ELDER_MAGUS_GUILE == 217080);
        CHECK(SPELL_VIGOR_OF_THE_OGRE_KING == 217085);
        CHECK(!kSpellsDireMaulSet.Contains(217069) && !kSpellsDireMaulSet.Contains(217090));
    }

    void TestEyeCrossing()
    {
        // 1000 maximum health: the line is 350.
        CHECK(kEyeHealthLinePct == 35);
        CHECK(CrossedHealthLine(349, 1, 1000, 35));     // 350 -> 349
        CHECK(CrossedHealthLine(100, 800, 1000, 35));   // 900 -> 100
        CHECK(!CrossedHealthLine(350, 50, 1000, 35));   // 400 -> 350: still at the line
        CHECK(!CrossedHealthLine(300, 40, 1000, 35));   // 340 -> 300: already below
        CHECK(!CrossedHealthLine(0, 500, 1000, 35));    // dead
        CHECK(!CrossedHealthLine(300, 0, 1000, 35));    // no damage
        CHECK(!CrossedHealthLine(300, 100, 0, 35));     // no maximum
        // Large health never overflows.
        CHECK(CrossedHealthLine(1000000, 2000000, 4000000, 35));
        // The lockout blocks a crossing; without it the crossing passes.
        CHECK(EyeShieldPasses(349, 1, 1000, false));
        CHECK(!EyeShieldPasses(349, 1, 1000, true));
        CHECK(!EyeShieldPasses(400, 1, 1000, false));
    }

    void TestEyeShield()
    {
        CHECK(kEyeShieldHealthPct == 10);
        CHECK(PctOf(8000, kEyeShieldHealthPct) == 800);
        CHECK(PctOf(8005, kEyeShieldHealthPct) == 800);  // rounded down
        CHECK(PctOf(0, kEyeShieldHealthPct) == 0);
        CHECK(PctOf(0xFFFFFFFFu, 100) == 0x7FFFFFFFu);    // never above INT32_MAX
    }

    void TestTempest()
    {
        CHECK(kTempestHealthLinePct == 35);
        // 1000 maximum health, line 350: the health before the heal is health now minus the effective heal.
        CHECK(BelowLineBeforeHeal(800, 500, 1000, 35));   // 300 before
        CHECK(BelowLineBeforeHeal(349, 0, 1000, 35));     // no effective heal (all overheal): 349 before
        CHECK(!BelowLineBeforeHeal(850, 500, 1000, 35));  // 350 before: at the line, not below
        CHECK(!BelowLineBeforeHeal(1000, 100, 1000, 35)); // 900 before
        CHECK(!BelowLineBeforeHeal(0, 0, 1000, 35));      // dead
        CHECK(!BelowLineBeforeHeal(500, 500, 1000, 35));  // nothing before: a dead unit raised by the heal
        CHECK(!BelowLineBeforeHeal(300, 100, 0, 35));     // no maximum
        // Every condition counts.
        CHECK(TempestPasses(true, true, true, 800, 500, 1000));
        CHECK(!TempestPasses(false, true, true, 800, 500, 1000));  // someone else's heal
        CHECK(!TempestPasses(true, false, true, 800, 500, 1000));  // a pet
        CHECK(!TempestPasses(true, true, false, 800, 500, 1000));  // a wearer with no mana
        CHECK(!TempestPasses(true, true, true, 900, 500, 1000));   // 400 before
    }

    void TestVigor()
    {
        CHECK(VigorStrikeFor(false) == SPELL_VIGOR_STRIKE);
        CHECK(VigorStrikeFor(true) == SPELL_VIGOR_STRIKE_RANGED);
    }

    bool Near(float a, float b)
    {
        return a - b < 0.001f && b - a < 0.001f;
    }

    void TestProcChance()
    {
        // Aura::CalcProcChance: the spell_proc chance times (1 + Proc Chance / 100); a set bonus has no item.
        CHECK(Near(ProcChancePct(10.0f, 0.0f), 10.0f));
        CHECK(Near(ProcChancePct(10.0f, 20.0f), 12.0f));
        CHECK(Near(ProcChancePct(50.0f, 50.0f), 75.0f));
        CHECK(Near(ProcChancePct(10.0f, -30.0f), 10.0f));
    }

    void TestCastGuard()
    {
        CastGuard guard;
        // Auto attacks (no spell) and periodic ticks always count.
        CHECK(guard.First(CastEvent{ 0, 0, 100, 0, 7, false }));
        CHECK(guard.First(CastEvent{ 0, 0, 100, 0, 7, false }));
        CHECK(guard.First(CastEvent{ 0x10, 5, 100, 0, 7, true }));
        CHECK(guard.First(CastEvent{ 0x10, 5, 100, 0, 7, true }));
        // A targeted cast: only its hit on its own target (a cleave's second target, a chain's bounce do not).
        CHECK(guard.First(CastEvent{ 0x20, 6, 200, 7, 7, false }));
        CHECK(!guard.First(CastEvent{ 0x20, 6, 200, 7, 8, false }));
        // An untargeted cast: its first event in that millisecond, then nothing more from the same spell object.
        CHECK(guard.First(CastEvent{ 0x30, 9, 300, 0, 7, false }));
        CHECK(!guard.First(CastEvent{ 0x30, 9, 300, 0, 8, false }));
        CHECK(!guard.First(CastEvent{ 0x30, 9, 300, 0, 9, false }));
        // The next cast (a new spell object, or a later millisecond) counts again.
        CHECK(guard.First(CastEvent{ 0x40, 9, 300, 0, 7, false }));
        CHECK(guard.First(CastEvent{ 0x40, 9, 301, 0, 7, false }));
    }
}

int main()
{
    TestIds();
    TestEyeCrossing();
    TestEyeShield();
    TestTempest();
    TestVigor();
    TestProcChance();
    TestCastGuard();
    return Report("dire_maul_set_bonuses_test");
}
