// Host tests for MeshlokLogic.h and boss_meshlok_rework.cpp (D4, Meshlok the Harvester; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health
// against the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the
// registration). D4 extends it with its own rules.
#include "../src/Maraudon/MeshlokLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Meshlok;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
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
        CHECK(kSpellSlice.first == 222510 && kSpellSlice.last == 222549);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1260 && kTagBlock.last == 1279);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302054 && kCreatureSlice.last == 302059);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::kBossCount);     // the rare has no slot (section 7 #13 A)
        CHECK(std::string(kKey) == R::kMeshlokKey);
        CHECK(kEntry == 12237);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior46) * double(R::HealthModifier::kMeshlok) - 1e-6);
        CHECK(built >= double(R::Health::kMeshlok.normal));
        CHECK(built <= double(R::Health::kMeshlok.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kMeshlok.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kMeshlok.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_meshlok_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_meshlok_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_meshlok_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "ScriptedAI(creature), _arena(MeshlokArena(), LeashOptions(kKey))"));
        CHECK(Has(text, "MeshlokDespawnNow(instance->GetData(DATA_MESHLOK_ROLL)"));
        CHECK(!Has(text, "BossAI("));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_meshlok_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("mara_meshlok_test");
}
