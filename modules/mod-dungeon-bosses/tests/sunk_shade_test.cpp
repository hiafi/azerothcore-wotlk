// Host tests for ShadeOfEranikusLogic.h and boss_shade_of_eranikus_rework.cpp (D6, the Shade of Eranikus; the stub
// WP-S0 pre-wired, handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key,
// the health, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D6 extends
// it with its own rules.
#include "../src/SunkenTemple/ShadeOfEranikusLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace ShadeOfEranikus;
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
        CHECK(kSpellSlice.first == 224060 && kSpellSlice.last == 224159);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1510 && kTagBlock.last == 1529);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302160 && kCreatureSlice.last == 302174);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_SHADE && kSlot == 8);
        CHECK(kEntry == 5709);
        CHECK(std::string(kKey) == R::kKeyShade);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kShade.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_shade_of_eranikus_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_shade_of_eranikus_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_shade_of_eranikus_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_SHADE)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_shade_of_eranikus_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("sunk_shade_test");
}
