// Host tests for WakeTheDreamerLogic.h and shade_of_eranikus_hard_mode.cpp (D6H, Wake the Dreamer; the stub WP-S0
// pre-wired, handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the
// health, and the stub's source rules (the package registration, the fight hooks, the boss's hard mode pull). D6H
// extends it with its own rules.
#include "../src/SunkenTemple/WakeTheDreamerLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace WakeTheDreamer;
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
        CHECK(kSpellSlice.first == 224160 && kSpellSlice.last == 224239);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1530 && kTagBlock.last == 1539);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302175 && kCreatureSlice.last == 302189);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_SHADE && kKillSlot == R::SLOT_HM_SHADE);
        CHECK(kEntry == 5709 && kFontEntry == 148512);
        CHECK(kGameObjectSlice.first == 301629 && kGameObjectSlice.last == 301629);
        CHECK(std::string(kKey) == R::kKeyShadeHardMode);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth == R::Health::kShadeHardMode);
        CHECK(Tune::kHealth >= R::Health::kShade.heroic);
    }

    void TestSource()
    {
        {
            std::string const text = ReadFile(SourceDir() / "shade_of_eranikus_hard_mode.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "void AddSC_shade_of_eranikus_hard_mode_rework()"));
            CHECK(Has(text, "SunkenTempleTest::RegisterBoss(WakeTheDreamer::kKey, TestCommands())"));
            CHECK(Has(text, "ShadeRework::WakeTheDreamerRegistered()"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "go_essence_font_wake.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "struct go_essence_font_wake : public GameObjectAI"));
            CHECK(Has(text, "RegisterDungeonReworkGameObjectAI(go_essence_font_wake, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "void AddSC_go_essence_font_wake_rework()"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "ShadeFight.h");
            CHECK(!text.empty());
            CHECK(Has(text, "class ShadeFight"));
            CHECK(Has(text, "class WakeTheDreamerPackage"));
            CHECK(Has(text, "void RegisterWakeTheDreamer(WakeTheDreamerFactory factory);"));
            CHECK(Has(text, "ShadeFight* FindShadeFight(Map* map);"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "boss_shade_of_eranikus_rework.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "_package = ShadeRework::CreateWakeTheDreamer(*this);"));
            CHECK(Has(text, "instance->GetData(DATA_SHADE_HM_PULL) != 0"));
            CHECK(Has(text, "SunkenTempleTest::HandleShadeHardMode"));
        }
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("sunk_wake_the_dreamer_test");
}
