// Host tests for MotherOfTheCentaurLogic.h, theradras_hard_mode.cpp and npc_zaetar_bound_spirit.cpp (D9H, the hard
// mode Mother of the Centaur; the stub WP-S0 pre-wired, handoff section 3.2): the spell slice, the tag block and the
// creature slice with the pinned entries, the keys, the health against the heroic, and the stubs' source rules (the
// test table registration, the Bound Spirit's refusal of bots, its arming through the instance only). D9H extends it
// with its own rules.
#include "../src/Maraudon/MotherOfTheCentaurLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace MotherOfTheCentaur;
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
        CHECK(kSpellSlice.first == 222910 && kSpellSlice.last == 223009);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1380 && kTagBlock.last == 1399);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302100 && kCreatureSlice.last == 302111);
        // The pinned names sit inside the slice.
        for (std::uint32_t id : { std::uint32_t(R::NPC_FIGHT_KHAN_FIRST), std::uint32_t(R::NPC_FIGHT_KHAN_LAST),
            std::uint32_t(R::NPC_WAR_STANDARD), std::uint32_t(R::NPC_ZAETAR_FREED),
            std::uint32_t(R::NPC_ZAETAR_BOUND_SPIRIT), std::uint32_t(R::NPC_SPIRIT_OF_GELK),
            std::uint32_t(R::NPC_SPIRIT_OF_KOLK), std::uint32_t(R::NPC_SPIRIT_OF_MAGRA) })
            CHECK(kCreatureSlice.Contains(id));
        CHECK(R::NPC_FIGHT_KHAN_LAST - R::NPC_FIGHT_KHAN_FIRST + 1 == 5);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKeys()
    {
        CHECK(kSlot == R::SLOT_THERADRAS && kEntry == 12201);
        CHECK(std::string(kKey) == R::kHardModeKey && std::string(kBoundSpiritKey) == R::kBoundSpiritKey);
        CHECK(kBoundSpiritEntry == 302107);
    }

    void TestHealth()
    {
        // The hard mode at least the heroic (mem:feedback_hard-mode-at-least-heroic).
        CHECK(Tune::kHealth == R::Health::kMother && Tune::kHealth >= R::Health::kTheradras.heroic);
        CHECK(Tune::kFightKhanHealth == 50000 && Tune::kWarStandardHealth == 15000);
    }

    void TestSource()
    {
        std::string const hard = ReadFile(SourceDir() / "theradras_hard_mode.cpp");
        CHECK(!hard.empty());
        CHECK(Has(hard, "void AddSC_theradras_hard_mode_rework()"));
        CHECK(Has(hard, "MaraudonTest::RegisterBoss(MotherOfTheCentaur::kKey, TestCommands())"));
        CHECK(!Has(hard, "struct boss_"));      // D9H runs inside Theradras's AI (TheradrasFight.h)

        std::string const bound = ReadFile(SourceDir() / "npc_zaetar_bound_spirit.cpp");
        CHECK(!bound.empty());
        CHECK(Has(bound, "RegisterDungeonReworkCreatureAI(npc_zaetar_bound_spirit, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(bound, "void AddSC_npc_zaetar_bound_spirit_rework()"));
        CHECK(Has(bound, "MaraudonTest::RegisterBoss(MotherOfTheCentaur::kBoundSpiritKey, TestCommands())"));
        // Rule 34: bots never arm; the instance is the only writer of the flag (rule 98).
        CHECK(Has(bound, "IsBotPlayer(player)"));
        CHECK(Has(bound, "instance->SetGuidData(DATA_HARD_MODE_ARM, player->GetGUID());"));
        CHECK(!Has(bound, "SetData(DATA_HARD_MODE_ARMED") && !Has(bound, "SetData(DATA_GM_HARD_MODE"));
        CHECK(!Has(bound, "DestroyItemCount("));    // the amulet is taken by the instance at the kill
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKeys();
    TestHealth();
    TestSource();
    return Report("mara_mother_of_the_centaur_test");
}
