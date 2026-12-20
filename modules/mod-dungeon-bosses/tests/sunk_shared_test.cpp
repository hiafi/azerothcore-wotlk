// Host tests for the Sunken Temple shared helpers (WP-S0; handoff section 3.11 P3, P4, P7): the buffed hit percent
// (BuffedPct, StackBonusPct, GrowthFactor), the throw away from a point (ThrowBearing, ThrowLanding: on the point it
// flies along the given bearing), the beat clock's pure half (BeatDueWithin, MsToBeat: 0 is no beat), and the engine
// half's source rules (SunkenTempleShared.cpp: NoAssist, the instance lookup by script name, bots by their missing
// socket, ThrowFrom through the kit's PushAlong, GripTo through JumpTo, BeatClock on game time and Condition::Custom).
#include "../src/SunkenTemple/SunkenTempleRework.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace SunkenTempleRework;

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

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestBuffedPct()
    {
        CHECK(Near(BuffedPct(20.f, 0.f), 20.f));
        CHECK(Near(BuffedPct(20.f, 50.f), 30.f));
        CHECK(Near(BuffedPct(20.f, -200.f), 0.f));
        CHECK(Near(StackBonusPct(3, 10.f), 30.f));
        CHECK(Near(StackBonusPct(9, 10.f, 5), 50.f));
        CHECK(Near(StackBonusPct(9, 10.f, 0), 90.f));      // 0: no cap (the heroic rule)
        CHECK(Near(BuffedPct(40.f, StackBonusPct(2, 20.f)), 56.f));
        CHECK(Near(GrowthFactor(0, 1.5f), 1.f));
        CHECK(Near(GrowthFactor(2, 1.5f), 2.25f));
        CHECK(Near(GrowthFactor(5, 1.5f, 2), 2.25f));
    }

    void TestThrow()
    {
        Vec2 const from{ 0.f, 0.f };
        CHECK(Near(ThrowBearing(from, Vec2{ 10.f, 0.f }, 2.f), 0.f));
        CHECK(Near(ThrowBearing(from, Vec2{ 0.2f, 0.1f }, 2.f), 2.f));     // on the point: the given bearing
        Vec2 const land = ThrowLanding(from, Vec2{ 0.f, 5.f }, 10.f, 0.f);
        CHECK(Near(land.x, 0.f) && Near(land.y, 15.f));
        Vec2 const onPoint = ThrowLanding(from, from, 8.f, 0.f);
        CHECK(Near(onPoint.x, 8.f) && Near(onPoint.y, 0.f));
        CHECK(kThrowOnPointYd > 0.f && kThrowOnPointYd < 1.f);
    }

    void TestBeat()
    {
        CHECK(!BeatDueWithin(1000, 0, 5000));               // no beat
        CHECK(MsToBeat(1000, 0) == 0xFFFFFFFFu);
        CHECK(BeatDueWithin(1000, 3000, 2000));
        CHECK(!BeatDueWithin(1000, 3001, 2000));
        CHECK(BeatDueWithin(5000, 3000, 0));                // past due
        CHECK(MsToBeat(1000, 3000) == 2000 && MsToBeat(4000, 3000) == 0);
    }

    void TestEngineSource()
    {
        std::string const text = ReadFile(SourceDir() / "SunkenTempleShared.cpp");
        CHECK(!text.empty());
        CHECK(Has(text, "me->SetAssistanceTimer(0);"));
        CHECK(Has(text, "!InstanceHasScript(o, kInstanceScriptName)"));
        CHECK(Has(text, "return !session || session->IsSocketClosed();"));
        CHECK(Has(text, "DungeonKit::PushAlong(unit, floor, ThrowBearing(from, at, onPointBearing), yd, options)"));
        CHECK(Has(text, "DungeonKit::JumpTo(unit, dest, DungeonKit::EdgeJumpSpeedXY(distance, flightMs)"));
        CHECK(Has(text, "GameTime::GetGameTimeMS()"));
        CHECK(Has(text, "BossMechanics::Condition::Custom("));
        CHECK(Has(text, "return !BeatDueWithin(NowMs(), *beat, windowMs);"));
        CHECK(Has(text, "rule.nonTank = false;"));         // rule 16: the tank is a random player
        std::string const header = ReadFile(SourceDir() / "SunkenTempleShared.h");
        CHECK(Has(header, "class BeatClock"));
        CHECK(Has(header, "BossMechanics::Condition HeldUntilWithin(uint32 windowMs) const;"));
        CHECK(Has(header, "bool IsBotPlayer(Player const* player);"));
    }
}

int main()
{
    TestBuffedPct();
    TestThrow();
    TestBeat();
    TestEngineSource();
    return Report("sunk_shared_test");
}
