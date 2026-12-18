// Host tests for TheradrasLogic.h and boss_princess_theradras_rework.cpp (D9, Princess Theradras; the stub WP-S0
// pre-wired, handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the
// health against the HealthModifier, the stub's source rules (NoAssist before UpdateVictim, the arena guard, the
// registration) and the hard mode hooks (TheradrasFight.h's registry, the pull read from the instance). D9 extends it
// with its own rules.
#include "../src/Maraudon/TheradrasLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Theradras;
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
        CHECK(kSpellSlice.first == 222830 && kSpellSlice.last == 222909);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1360 && kTagBlock.last == 1379);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302092 && kCreatureSlice.last == 302099);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_THERADRAS && kSlot == 7);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 12201);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior48) * double(R::HealthModifier::kTheradras) - 1e-6);
        CHECK(built >= double(R::Health::kTheradras.normal));
        CHECK(built <= double(R::Health::kTheradras.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kTheradras.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kTheradras.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_princess_theradras_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_princess_theradras_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_princess_theradras_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_THERADRAS), _arena(ArenaFor(SLOT_THERADRAS), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_THERADRAS;"));
        CHECK(Has(text, "OnBossPull(me, kKey, _hardMode);"));
        // The hard mode: the instance's pull decision, the package's factory, the registry kept here.
        CHECK(Has(text, "public BossAI, public TheradrasRework::TheradrasFight"));
        CHECK(Has(text, "_hardMode = instance && instance->GetData(DATA_HARD_MODE_PULL) != 0;"));
        CHECK(Has(text, "_package = TheradrasRework::CreateMotherOfTheCentaur(*this);"));
        CHECK(Has(text, "void RegisterMotherOfTheCentaur(MotherOfTheCentaurFactory factory)"));
        CHECK(Has(text, "TheradrasFight* FindTheradrasFight(Map* map)"));
        // Zaetar's Spirit is the instance's summon (the stock SmartAI's row is inert): never summoned here.
        CHECK(!Has(text, "NPC_ZAETARS_SPIRIT"));
        CHECK(!Has(text, "ITEM_AMULET_OF_UNION"));      // the amulet is the instance's to take
        std::string const fight = ReadFile(SourceDir() / "TheradrasFight.h");
        CHECK(Has(fight, "class MotherOfTheCentaurPackage"));
        CHECK(Has(fight, "std::unique_ptr<MotherOfTheCentaurPackage> CreateMotherOfTheCentaur("));
        CHECK(Has(fight, "TheradrasFight* FindTheradrasFight(Map* map);"));
        CHECK(Has(text, "void AddSC_boss_princess_theradras_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    return Report("mara_theradras_test");
}
