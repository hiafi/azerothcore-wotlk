// Host tests for JammalanOgomLogic.h and boss_jammalan_ogom_rework.cpp (D4, Jammal'an and Ogom; the stub WP-S0
// pre-wired, handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the
// health, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D4 extends it
// with its own rules.
#include "../src/SunkenTemple/JammalanOgomLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace JammalanOgom;
namespace R = SunkenTempleRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "SunkenTemple";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 223860 && kSpellSlice.last == 223959);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1470 && kTagBlock.last == 1489);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302145 && kCreatureSlice.last == 302149);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_JAMMALAN && kSlot == 3);
        CHECK(kEntryJammalan == 5710 && kEntryOgom == 5711);
        CHECK(kCreditSpell == 224500);
        CHECK(std::string(kKey) == R::kKeyJammalan);
    }

    void TestHealth()
    {
        CHECK(Tune::kEachHealth.normal == R::Health::kJammalanOgomEach.normal);
        CHECK(Tune::kSurvivorHealth.normal > Tune::kEachHealth.normal);
        CHECK(Tune::kEachHealth.heroic > Tune::kEachHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_jammalan_ogom_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_jammalan_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_jammalan_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_JAMMALAN)"));
        }
        {
            std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_ogom_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_ogom_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_JAMMALAN)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_jammalan_ogom_rework()"));
        // Slot 3 goes DONE at the second death only (rule 149).
        CHECK(Has(text, "if (PartnerAlive())"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("sunk_jammalan_ogom_test");
}
