// Host tests for WardensReturnLogic.h and atalalarion_hard_mode.cpp (D7H, The Wardens Return; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health, and
// the stub's source rules (the package registration, the fight hooks, the boss's hard mode pull). D7H extends it with
// its own rules.
#include "../src/SunkenTemple/WardensReturnLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace WardensReturn;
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
        CHECK(kSpellSlice.first == 224370 && kSpellSlice.last == 224449);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1560 && kTagBlock.last == 1569);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302195 && kCreatureSlice.last == 302209);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_ATALALARION && kKillSlot == R::SLOT_HM_ATALALARION);
        CHECK(kEntry == 8580);
        CHECK(std::string(kKey) == R::kKeyAtalHardMode);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth == R::Health::kAtalHardMode);
        CHECK(Tune::kHealth >= R::Health::kAtalalarion.heroic);
        CHECK(Tune::kPitDefenderHealth >= R::Health::kStatueDefender.normal);
    }

    void TestSource()
    {
        {
            std::string const text = ReadFile(SourceDir() / "atalalarion_hard_mode.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "void AddSC_atalalarion_hard_mode_rework()"));
            CHECK(Has(text, "SunkenTempleTest::RegisterBoss(WardensReturn::kKey, TestCommands())"));
            CHECK(Has(text, "AtalalarionRework::WardensReturnRegistered()"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "AtalalarionFight.h");
            CHECK(!text.empty());
            CHECK(Has(text, "class AtalalarionFight"));
            CHECK(Has(text, "class WardensReturnPackage"));
            CHECK(Has(text, "void RegisterWardensReturn(WardensReturnFactory factory);"));
            CHECK(Has(text, "AtalalarionFight* FindAtalalarionFight(Map* map);"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "boss_atalalarion_rework.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "_package = AtalalarionRework::CreateWardensReturn(*this);"));
            CHECK(Has(text, "instance->GetData(DATA_ATAL_HM_PULL) != 0"));
            CHECK(Has(text, "SunkenTempleTest::HandleAtalHardMode"));
        }
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("sunk_wardens_return_test");
}
