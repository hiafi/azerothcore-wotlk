// Host tests for BaronAquanisLogic.h and boss_baron_aquanis_rework.cpp (D1, Baron Aquanis; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against
// the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D1
// extends it with its own rules.
#include "../src/BlackfathomDeeps/BaronAquanisLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace BaronAquanis;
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
        CHECK(kSpellSlice.first == 221000 && kSpellSlice.last == 221059);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 900 && kTagBlock.last == 919);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsBaron.Contains(kTagBlock.first) && R::kDrillTagsBaron.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_BARON && kSlot == 4);
        CHECK(kEntry == 12876);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_baron_aquanis_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_baron_aquanis_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin23) * double(R::HealthModifier::kBaron) - 1e-6);
        CHECK(built >= double(R::Health::kBaron.normal));
        CHECK(built <= double(R::Health::kBaron.normal) + 5.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_baron_aquanis_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_baron_aquanis_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_BARON), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_baron_aquanis_rework()") != std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestSource();
    return Report("blackfathom_deeps_baron_aquanis_test");
}
