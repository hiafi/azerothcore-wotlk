// Host tests for MordreshLogic.h and boss_mordresh_fire_eye_rework.cpp (D3, Mordresh Fire Eye; the stub WP-S0
// pre-wired, handoff section 3.2): the spell slice and the tag block, the entry and the key, the health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D3
// extends it with its own rules.
#include "../src/RazorfenDowns/MordreshLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Mordresh;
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
        CHECK(kSpellSlice.first == 221760 && kSpellSlice.last == 221819);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1100 && kTagBlock.last == 1119);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsMordresh.first == kTagBlock.first && R::kDrillTagsMordresh.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_MORDRESH && kSlot == 1);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 7357);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthMage37) * double(R::HealthModifier::kMordresh) - 1e-6);
        CHECK(built >= double(R::Health::kMordresh.normal));
        CHECK(built <= double(R::Health::kMordresh.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kMordresh.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kMordresh.heroic);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_mordresh_fire_eye_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_mordresh_fire_eye_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_mordresh_fire_eye_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_MORDRESH), LeashOptions(kKey))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_mordresh_fire_eye_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("razorfen_downs_mordresh_fire_eye_test");
}
