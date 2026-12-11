// Host tests for WillixDefenseLogic.h (Q): the ids against the reservation and the instance header; the waves (sizes,
// clock, slots on the mouth's line and apart); the start, offer, win and reload rules; the kit offer; the source pins
// (the registrations, no IGNORE_PATHFINDING, a SummonSet, the fail despawn with the 30 s respawn, bots never start,
// Reset leaves the defense alone).
#include "../src/RazorfenKraul/WillixDefenseLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;
namespace W = RazorfenKraulWillix;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul";
    }

    float Dist(DungeonKit::Vec2 a, DungeonKit::Vec2 b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    void TestIds()
    {
        CHECK(W::kQuestWillix == 1144 && W::kQuestTubers == 1221 && W::kNpcAgamar == 4514);
        CHECK(W::kFactionStock == 69 && W::kFactionDefense == 113);
        CHECK(W::kGossipMenuGoblin == 5300064 && W::kGossipMenuWillix == 5300065);
        CHECK(W::kNpcTextGoblin == 900123 && W::kNpcTextWillixReady == 900124);
        CHECK(W::kGossipActionStart != W::kGossipActionKit);
        CHECK(W::kTuberKit[0] == 5880 && W::kTuberKit[1] == 5897 && W::kTuberKit[2] == 6684);
        CHECK(W::SAY_START == 0 && W::SAY_AGGRO == 2 && W::SAY_WIN == 9);
        // the goblins sit in Q's creature slice and the instance header names them
        CHECK(NPC_ENTRANCE_GOBLIN == 301875 && NPC_END_GOBLIN == 301876 && NPC_WILLIX == 4508);
        CHECK(kCreaturesReservation.Contains(NPC_ENTRANCE_GOBLIN) && kCreaturesReservation.Contains(NPC_END_GOBLIN));
        // the texts: no em dash, under the client's box length
        for (char const* text : { W::kStartOptionText, W::kStartBoxText, W::kKitOptionText })
        {
            std::string const s(text);
            CHECK(!s.empty() && s.size() < 256 && s.find("\xE2\x80\x94") == std::string::npos);
        }
    }

    void TestWaves()
    {
        CHECK(W::kWaveCount == 3);
        CHECK(W::WaveSize(0) == 3 && W::WaveSize(1) == 4 && W::WaveSize(2) == 5 && W::WaveSize(3) == 0);
        CHECK(W::TotalWaveUnits() == 12);
        CHECK(W::WaveDueMs(0) == 5000 && W::WaveDueMs(1) == 25000 && W::WaveDueMs(2) == 45000);
        CHECK(W::WavesDue(0) == 0 && W::WavesDue(4999) == 0 && W::WavesDue(5000) == 1);
        CHECK(W::WavesDue(24999) == 1 && W::WavesDue(25000) == 2 && W::WavesDue(45000) == 3);
        CHECK(W::WavesDue(1000000) == 3);
        CHECK(W::kWaveIntervalMs == 20000 && W::kCreditRangeYd == 40.f && W::kRespawnSec == 30);

        // the way in points from the outer mouth to the inner point, a unit vector
        DungeonKit::Vec2 const in = W::InwardDir();
        CHECK(std::fabs(std::hypot(in.x, in.y) - 1.f) < 1e-4f);
        CHECK(in.y < 0.f);                                      // toward Willix (south of the mouth)
        float const facing = W::InwardFacing();
        CHECK(facing >= 0.f && facing < 6.2832f);
        CHECK(std::fabs(std::cos(facing) - in.x) < 1e-4f && std::fabs(std::sin(facing) - in.y) < 1e-4f);

        // the slots: the first row centered on the outer point, every slot apart, further rows back out of the cave
        DungeonKit::Vec2 const outer{ W::kMouthOuter.x, W::kMouthOuter.y };
        DungeonKit::Vec2 const willix = kWillixSpot.XY();
        CHECK(Dist(W::WaveSlot(1), outer) < 1e-3f);
        for (std::uint32_t i = 0; i < W::WaveSize(2); ++i)
        {
            CHECK(Dist(W::WaveSlot(i), outer) < 6.f);
            CHECK(Dist(W::WaveSlot(i), willix) > 30.f);         // they walk in, never on top of him
            for (std::uint32_t j = i + 1; j < W::WaveSize(2); ++j)
                CHECK(Dist(W::WaveSlot(i), W::WaveSlot(j)) >= 1.4f);
        }
        CHECK(Dist(W::WaveSlot(4), willix) > Dist(W::WaveSlot(1), willix));
    }

    void TestRules()
    {
        CHECK(W::StartAllowed(WILLIX_IDLE) && W::StartAllowed(WILLIX_FAILED));
        CHECK(!W::StartAllowed(WILLIX_RUNNING) && !W::StartAllowed(WILLIX_DONE));
        // the start is a legal move in the instance's machine from every state it is allowed in
        for (std::uint32_t s = 0; s < kWillixStateCount; ++s)
            if (W::StartAllowed(s))
                CHECK(WillixDefenseAdvance(s, WILLIX_RUNNING));

        CHECK(W::AcceptStarts(WILLIX_IDLE, false) && !W::AcceptStarts(WILLIX_IDLE, true));
        CHECK(!W::AcceptStarts(WILLIX_DONE, false) && !W::AcceptStarts(WILLIX_RUNNING, false));

        CHECK(W::StartOffered(WILLIX_IDLE, true, true, false, false));
        CHECK(W::StartOffered(WILLIX_FAILED, true, true, false, false));
        CHECK(!W::StartOffered(WILLIX_IDLE, true, true, false, true));      // bot
        CHECK(!W::StartOffered(WILLIX_IDLE, false, true, false, false));    // not holding it
        CHECK(!W::StartOffered(WILLIX_IDLE, true, false, false, false));    // dead
        CHECK(!W::StartOffered(WILLIX_IDLE, true, true, true, false));      // in combat
        CHECK(!W::StartOffered(WILLIX_DONE, true, true, false, false));
        CHECK(!W::StartOffered(WILLIX_RUNNING, true, true, false, false));

        CHECK(!W::DefenseWon(0, 0) && !W::DefenseWon(2, 0) && !W::DefenseWon(3, 1) && W::DefenseWon(3, 0));

        CHECK(W::StateAfterWin(1) == WILLIX_DONE && W::StateAfterWin(0) == WILLIX_IDLE);
        CHECK(WillixDefenseAdvance(WILLIX_RUNNING, W::StateAfterWin(0)));
        CHECK(WillixDefenseAdvance(WILLIX_RUNNING, W::StateAfterWin(5)));
        CHECK(WillixDefenseAdvance(WILLIX_RUNNING, WILLIX_FAILED));

        CHECK(W::ResetStateOnCreate(WILLIX_RUNNING) && W::ResetStateOnCreate(WILLIX_FAILED));
        CHECK(!W::ResetStateOnCreate(WILLIX_IDLE) && !W::ResetStateOnCreate(WILLIX_DONE));
        for (std::uint32_t s = 0; s < kWillixStateCount; ++s)
            if (W::ResetStateOnCreate(s))
                CHECK(WillixDefenseAdvance(s, WILLIX_IDLE));

        CHECK(W::KitOffered(true, true, false));
        CHECK(!W::KitOffered(true, true, true) && !W::KitOffered(false, true, false));
        CHECK(!W::KitOffered(true, false, false));
    }

    void TestSource()
    {
        std::string const file = ReadFile(SourceDir() / "npc_willix_defense_rework.cpp");
        CHECK(!file.empty() && file.find("*/") != std::string::npos);
        std::string const text = file.substr(file.find("*/"));     // the code below the header comment
        CHECK(Count(text, "RegisterDungeonReworkCreatureAI(npc_willix_defense_rework,") == 1);
        CHECK(Count(text, "RegisterDungeonReworkCreatureAI(npc_rfk_quest_goblin_rework,") == 1);
        CHECK(Count(text, "RazorfenKraulKit::SummonSet _waves;") == 1);
        CHECK(Count(text, "_waves.DespawnAll(me);") == 1);
        CHECK(Count(text, "IGNORE_PATHFINDING") == 0);
        CHECK(Count(text, "me->DespawnOrUnsummon(Milliseconds(kCorpseMs), Seconds(kRespawnSec));") == 1);
        CHECK(Count(text, "player->FailQuest(kQuestWillix);") == 1);
        CHECK(Count(text, "player->AreaExploredOrEventHappens(kQuestWillix);") == 1);
        // W32: the hand-in mark on the spot
        CHECK(Count(text, "SendQuestGiverStatus(uint8(player->GetQuestDialogStatus(me)), me->GetGUID());") == 1);
        CHECK(Count(text, "IsWithinDist(me, kCreditRangeYd)") == 1);
        CHECK(Count(text, "IsBotPlayer(player)") >= 3);                             // accept, offer, kit
        CHECK(Count(text, "void Reset() override { }") == 2);                       // an evade never ends the defense
        CHECK(Count(text, "NoAssist(me);") == 1);
        CHECK(Count(text, "std::vector<ObjectGuid>") == 0 && Count(text, "GuidList") == 0);
        CHECK(Count(text, "SetFaction(kFactionDefense)") == 1 && Count(text, "SetFaction(kFactionStock)") == 1);
        // no raw numbers of the Logic header in the engine file
        CHECK(Count(text, "1144") == 0 && Count(text, "4514") == 0 && Count(text, "5300064") == 0);
        CHECK(Count(text, "40.f") == 0 && Count(text, "20000") == 0);
    }
}

int main()
{
    TestIds();
    TestWaves();
    TestRules();
    TestSource();
    return Report("razorfen_kraul_willix_test");
}
