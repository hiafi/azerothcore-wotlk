// Host tests for TheLongColdLogic.h, amnennar_hard_mode.cpp and go_coldbringers_phylactery.cpp (D6H, The Long Cold
// and the Coldbringer's Phylactery; the stub WP-S0 pre-wired, handoff section 3.2): the spell slice and the tag block,
// the entry and the key, the hard mode's health against heroic, and the stubs' source rules (the Phylactery refuses
// bots and players in combat, the instance flag first, the registration lines). D6H extends it with its own rules.
#include "../src/RazorfenDowns/TheLongColdLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace TheLongCold;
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
        CHECK(kSpellSlice.first == 221980 && kSpellSlice.last == 222079);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1170 && kTagBlock.last == 1189);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsLongCold.first == kTagBlock.first && R::kDrillTagsLongCold.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_AMNENNAR && kSlot == 3);
        CHECK(std::string(kKey) == R::kLongColdKey);
        CHECK(kEntry == 7358);
    }

    void TestNumbersAndIds()
    {
        // The hard mode is at least heroic on every value (memory rule): his health first.
        CHECK(Tune::kHealth == 560000 && Tune::kHealth >= R::Health::kAmnennar.heroic);
        CHECK(kPhylacteryEntry == 301590 && R::kGameObjectsReservation.Contains(kPhylacteryEntry));
        CHECK(std::string(kPhylacteryKey) == R::kPhylacteryKey);
        // The arming rules are the instance's (RazorfenDownsRework.h; razorfen_downs_test pins them).
        CHECK(R::PhylacteryOpen(true, R::kGongNotRung) && !R::PhylacteryOpen(false, R::kGongNotRung));
    }

    void TestSource()
    {
        std::string const package = ReadFile(SourceDir() / "amnennar_hard_mode.cpp");
        CHECK(!package.empty());
        CHECK(Has(package, "RazorfenDownsTest::RegisterBoss(TheLongCold::kKey, TestCommands())"));
        CHECK(Has(package, "void AddSC_amnennar_hard_mode_rework()"));
        std::string const go = ReadFile(SourceDir() / "go_coldbringers_phylactery.cpp");
        CHECK(!go.empty());
        // Rule 34: bots never use the Phylactery; a user in combat is refused too; the instance flag first (rule 98).
        CHECK(Has(go, "if (IsBotPlayer(player) || player->IsInCombat())"));
        CHECK(Has(go, "instance->SetData(DATA_LONG_COLD_ARMED, wanted);"));
        CHECK(Has(go, "RegisterDungeonReworkGameObjectAI(go_coldbringers_phylactery, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(go, "void AddSC_go_coldbringers_phylactery_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestNumbersAndIds();
    TestSource();
    return Report("razorfen_downs_the_long_cold_test");
}
