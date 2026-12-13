// Host tests for AmnennarLogic.h and boss_amnennar_the_coldbringer_rework.cpp (D6, Amnennar the Coldbringer; the stub
// WP-S0 pre-wired, handoff section 3.2): the spell slice and the tag block, the entry and the key, the health against
// the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D6
// extends it with its own rules.
#include "../src/RazorfenDowns/AmnennarLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Amnennar;
namespace R = RazorfenDownsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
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
        CHECK(kSpellSlice.first == 221900 && kSpellSlice.last == 221979);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1150 && kTagBlock.last == 1169);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsAmnennar.first == kTagBlock.first && R::kDrillTagsAmnennar.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_AMNENNAR && kSlot == 3);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 7358);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin37) * double(R::HealthModifier::kAmnennar) - 1e-6);
        CHECK(built >= double(R::Health::kAmnennar.normal));
        CHECK(built <= double(R::Health::kAmnennar.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kAmnennar.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kAmnennar.heroic);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_amnennar_the_coldbringer_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_amnennar_the_coldbringer_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_amnennar_the_coldbringer_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_AMNENNAR), LeashOptions(kKey))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_amnennar_the_coldbringer_rework()"));
        // The hard mode hooks (AmnennarFight.h): the pull reads the instance's decision; the registry lives here.
        CHECK(Has(text, "_hardMode = instance && instance->GetData(DATA_LONG_COLD_PULL) != 0;"));
        CHECK(Has(text, "_package = AmnennarRework::CreateAmnennarHardMode(*this);"));
        CHECK(Has(text, "DungeonKit::ArenaGuard* Guard() override { return &_arena; }"));
        CHECK(Has(text, "AmnennarFight* FindAmnennarFight(Map* map)"));
        CHECK(Has(text, "map->GetId() != kMapRazorfenDowns"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("razorfen_downs_amnennar_test");
}
