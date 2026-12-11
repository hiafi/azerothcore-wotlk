// Host tests for TheVoidLogic.h, akumai_hard_mode.cpp and go_twilight_reliquary.cpp (D8H, The Void and the Twilight
// Reliquary; the stub WP-S0 pre-wired, handoff section 3.2): the spell slice and the tag block, the instance's arming
// rules the package consumes (ReliquaryOpen, VoidArmAllowed, VoidPull, VoidLootLit, GmVoidAllowed), the hard mode's
// health against heroic, and the stubs' source rules (the Reliquary refuses bots, registration lines).
#include "../src/BlackfathomDeeps/TheVoidLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace TheVoid;
namespace R = BlackfathomDeepsRework;

namespace
{
    std::uint32_t constexpr kNotStarted = DungeonKit::State::NotStarted;
    std::uint32_t constexpr kInProgress = DungeonKit::State::InProgress;
    std::uint32_t constexpr kDone = DungeonKit::State::Done;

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
        CHECK(kSpellSlice.first == 221480 && kSpellSlice.last == 221539);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1040 && kTagBlock.last == 1049);
        CHECK(R::kDrillTagsAkumai.Contains(kTagBlock.first) && R::kDrillTagsAkumai.Contains(kTagBlock.last));
        CHECK(!Akumai::kTagBlock.Contains(kTagBlock.first) && !kTagBlock.Contains(Akumai::kTagBlock.last));
        CHECK(kSlot == R::SLOT_AKUMAI && kEntry == 4829 && kReliquaryEntry == 301580);
        CHECK(R::kGameObjectsReservation.Contains(kReliquaryEntry));
        CHECK(std::string(kKey) == R::kVoidKey && std::string(kReliquaryKey) == R::kReliquaryKey);
    }

    void TestArming()
    {
        // The Reliquary: heroic, Kelris DONE, Aku'mai neither fighting nor DONE.
        CHECK(R::ReliquaryOpen(true, kDone, kNotStarted));
        CHECK(!R::ReliquaryOpen(false, kDone, kNotStarted));
        CHECK(!R::ReliquaryOpen(true, kNotStarted, kNotStarted));
        CHECK(!R::ReliquaryOpen(true, kInProgress, kNotStarted));
        CHECK(!R::ReliquaryOpen(true, kDone, kInProgress));
        CHECK(!R::ReliquaryOpen(true, kDone, kDone));
        // A use arms, a second use disarms; a repeat of the same value is refused.
        CHECK(R::VoidArmAllowed(true, kDone, kNotStarted, 0, 1));
        CHECK(R::VoidArmAllowed(true, kDone, kNotStarted, 1, 0));
        CHECK(!R::VoidArmAllowed(true, kDone, kNotStarted, 1, 1));
        CHECK(!R::VoidArmAllowed(true, kDone, kNotStarted, 0, 0));
        CHECK(!R::VoidArmAllowed(true, kDone, kInProgress, 0, 1));
        CHECK(!R::VoidArmAllowed(false, kDone, kNotStarted, 0, 1));
        // The pull and the loot bit (set at the pull, never in JustDied).
        CHECK(R::VoidPull(true, 1) && !R::VoidPull(false, 1) && !R::VoidPull(true, 0));
        CHECK(R::VoidLootLit(true, kInProgress) && !R::VoidLootLit(true, kNotStarted) && !R::VoidLootLit(false,
            kInProgress));
        // The GM path: heroic only to arm; never while she fights or once she is DONE.
        CHECK(R::GmVoidAllowed(true, kNotStarted, 1) && R::GmVoidAllowed(false, kNotStarted, 0));
        CHECK(!R::GmVoidAllowed(false, kNotStarted, 1) && !R::GmVoidAllowed(true, kInProgress, 0));
        CHECK(!R::GmVoidAllowed(true, kDone, 1));
    }

    void TestNumbers()
    {
        // The hard mode is at least heroic on every value (memory rule): her health first.
        CHECK(Tune::kHealth == 600000);
        CHECK(Tune::kHealth >= R::Health::kAkumai.heroic);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSource()
    {
        std::string const hard = ReadFile(SourceDir() / "akumai_hard_mode.cpp");
        CHECK(hard.find("void AddSC_akumai_hard_mode_rework()") != std::string::npos);
        CHECK(hard.find("BlackfathomDeepsTest::RegisterBoss(TheVoid::kKey") != std::string::npos);
        std::string const reliquary = ReadFile(SourceDir() / "go_twilight_reliquary.cpp");
        CHECK(reliquary.find("RegisterDungeonReworkGameObjectAI(go_twilight_reliquary, "
            "BlackfathomDeepsRework::kInstanceScriptName)") != std::string::npos);
        CHECK(reliquary.find("void AddSC_go_twilight_reliquary_rework()") != std::string::npos);
        // Bots never use the Reliquary (rule 34 as substituted), checked before the write.
        std::size_t const bot = reliquary.find("IsBotPlayer(player)");
        std::size_t const write = reliquary.find("instance->SetData(DATA_VOID_ARMED");
        CHECK(bot != std::string::npos && write != std::string::npos && bot < write);
        CHECK(std::string(R::kReliquaryScriptName) == "go_twilight_reliquary");
    }
}

int main()
{
    TestSliceAndTags();
    TestArming();
    TestNumbers();
    TestSource();
    return Report("blackfathom_deeps_the_void_test");
}
