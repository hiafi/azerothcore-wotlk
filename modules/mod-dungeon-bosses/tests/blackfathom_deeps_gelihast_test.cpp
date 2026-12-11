// Host tests for GelihastLogic.h and boss_gelihast_rework.cpp (D4, Gelihast; the stub WP-S0 pre-wired, handoff
// section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration).
// D4 extends it with its own rules.
#include "../src/BlackfathomDeeps/GelihastLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Gelihast;
namespace R = BlackfathomDeepsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "BlackfathomDeeps";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221180 && kSpellSlice.last == 221239);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 960 && kTagBlock.last == 979);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsGelihast.Contains(kTagBlock.first) && R::kDrillTagsGelihast.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_GELIHAST && kSlot == 2);
        CHECK(kEntry == 6243);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_gelihast_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_gelihast_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior24) * double(R::HealthModifier::kGelihast) - 1e-6);
        CHECK(built >= double(R::Health::kGelihast.normal));
        CHECK(built <= double(R::Health::kGelihast.normal) + 5.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_gelihast_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_gelihast_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_GELIHAST), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_gelihast_rework()") != std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestSource();
    return Report("blackfathom_deeps_gelihast_test");
}
