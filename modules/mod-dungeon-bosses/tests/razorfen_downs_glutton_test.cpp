// Host tests for GluttonLogic.h and boss_glutton_rework.cpp (D4, Glutton; the stub WP-S0 pre-wired, handoff section
// 3.2): the spell slice and the tag block, the entry and the key, the health against the HealthModifier, and the stub's
// source rules (NoAssist before UpdateVictim, the arena guard, the registration). D4 extends it with its own rules.
#include "../src/RazorfenDowns/GluttonLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Glutton;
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
        CHECK(kSpellSlice.first == 221820 && kSpellSlice.last == 221879);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1120 && kTagBlock.last == 1139);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsGlutton.first == kTagBlock.first && R::kDrillTagsGlutton.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_GLUTTON && kSlot == 2);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 8567);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior37) * double(R::HealthModifier::kGlutton) - 1e-6);
        CHECK(built >= double(R::Health::kGlutton.normal));
        CHECK(built <= double(R::Health::kGlutton.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kGlutton.normal && Tune::kHealth.heroic == R::Health::kGlutton.heroic);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_glutton_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_glutton_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_glutton_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_GLUTTON), LeashOptions(kKey))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_glutton_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("razorfen_downs_glutton_test");
}
