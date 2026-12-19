// Host tests for AtalalarionLogic.h and boss_atalalarion_rework.cpp (D7, Atal'alarion; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health, and
// the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D7 extends it with its own
// rules.
#include "../src/SunkenTemple/AtalalarionLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Atalalarion;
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
        CHECK(kSpellSlice.first == 224240 && kSpellSlice.last == 224309);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1540 && kTagBlock.last == 1559);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302190 && kCreatureSlice.last == 302194);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_ATALALARION && kSlot == 0);
        CHECK(kEntry == 8580);
        CHECK(kGameObjectSlice.first == 301623 && kGameObjectSlice.last == 301628);
        CHECK(std::string(kKey) == R::kKeyAtalalarion);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kAtalalarion.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_atalalarion_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_atalalarion_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_atalalarion_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_ATALALARION)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_atalalarion_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("sunk_atalalarion_test");
}
