// Host tests for IdolLogic.h and boss_the_idol_rework.cpp (D1, The Idol and Plaguemaw; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice and the tag block, the entry and the key, the health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D1
// extends it with its own rules.
#include "../src/RazorfenDowns/IdolLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Idol;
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
        CHECK(kSpellSlice.first == 221600 && kSpellSlice.last == 221699);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1060 && kTagBlock.last == 1079);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsIdol.first == kTagBlock.first && R::kDrillTagsIdol.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_IDOL && kSlot == 4);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 8516);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior37) * double(R::HealthModifier::kPlaguemaw) - 1e-6);
        CHECK(built >= double(R::Health::kPlaguemaw.normal));
        CHECK(built <= double(R::Health::kPlaguemaw.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kPlaguemaw.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kPlaguemaw.heroic);
    }

    void TestUnits()
    {
        CHECK(kPlaguemawEntry == 7356 && kActionPlaguemawDied == 1);
        CHECK(R::kCreaturesIdol.Contains(R::NPC_PATRON) && R::kCreaturesIdol.Contains(R::NPC_IDOL_MOUTH_TRIGGER));
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_the_idol_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_plaguemaw_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_plaguemaw_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_IDOL), LeashOptions(\"plaguemaw\"))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_the_idol_rework()"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_belnistrasz_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        // Plaguemaw's death tells the controller; the controller owns slot 4 and writes its DONE.
        CHECK(Has(text, "controller->AI()->DoAction(Idol::kActionPlaguemawDied);"));
        CHECK(Has(text, "instance->SetBossState(SLOT_IDOL, DONE);"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestUnits();
    TestSource();
    return Report("razorfen_downs_the_idol_test");
}
