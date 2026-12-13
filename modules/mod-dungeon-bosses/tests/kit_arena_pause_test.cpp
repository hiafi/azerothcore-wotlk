// Host tests for the arena guard's pause (Razorfen Downs KT-RFD, F67: The Long Cold's Cast Down puts the whole group
// 139-201 yd down the ramp while Amnennar stays): DungeonKit::GuardPause (reason bits, the safety limit) and pins on
// ArenaGuard.cpp (the paused tick skips the grips, the switch, the leash and the nobody-inside evade, and keeps the
// hold and the no-players wipe check by option; Resume starts every grace over; Reset and Configure lift every pause;
// an unpaused guard runs the old path unchanged).
#include "DungeonKitArena.h"
#include "check.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace DungeonKit;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path KitDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Kit";
    }

    // The body of `fn` (from its signature to the next "\n    }\n" at the namespace's indent).
    std::string Body(std::string const& text, std::string const& signature)
    {
        std::size_t const at = text.find(signature);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    void TestReasons()
    {
        GuardPause p;
        CHECK(!p.Paused() && p.Reasons() == 0);
        CHECK(p.Set(2));                    // paused now
        CHECK(p.Paused() && p.Reasons() == 2);
        CHECK(!p.Set(1));                   // a second reason: already paused
        CHECK(p.Reasons() == 3);
        CHECK(!p.Clear(2));                 // still paused by 1
        CHECK(p.Paused() && p.Reasons() == 1);
        CHECK(!p.Clear(4));                 // a bit never set
        CHECK(p.Clear(1));                  // the last bit: resumed
        CHECK(!p.Paused());
        CHECK(!p.Clear(1));                 // not paused: no change
        // reason 0 counts as the default bit
        CHECK(p.Set(0) && p.Reasons() == 1);
        CHECK(p.Clear(0) && !p.Paused());
    }

    void TestSafety()
    {
        GuardPause p;
        CHECK(!p.Update(100000, 1000));     // not paused: nothing to lift
        p.Set(2);
        CHECK(!p.Update(999, 1000));
        CHECK(p.PausedMs() == 999);
        CHECK(p.Update(1, 1000));           // lifted once
        CHECK(!p.Paused() && p.Reasons() == 0);
        CHECK(!p.Update(5000, 1000));
        // no limit: never lifted
        p.Set(2);
        CHECK(!p.Update(10000000, 0) && p.Paused());
        // a new pause starts its clock over; a second reason does not
        p.Reset();
        p.Set(1);
        p.Update(800, 1000);
        p.Set(2);
        CHECK(p.PausedMs() == 800);
        p.Clear(1);
        p.Clear(2);
        p.Set(1);
        CHECK(p.PausedMs() == 0);
        p.Reset();
        CHECK(!p.Paused() && p.PausedMs() == 0);
    }

    // Razorfen Downs F-1a (user #56 C): the nobody-inside evade's own hold, apart from the pause.
    void TestEvadeHold()
    {
        GuardPause p;
        CHECK(!p.EvadeHeld() && p.EvadeHolds() == 0);
        CHECK(p.HoldEvade(2));
        CHECK(p.EvadeHeld() && !p.Paused());        // the guard runs; only that evade waits
        CHECK(!p.HoldEvade(1) && p.EvadeHolds() == 3);
        CHECK(!p.ReleaseEvade(2) && p.EvadeHeld());
        CHECK(p.ReleaseEvade(1) && !p.EvadeHeld());
        CHECK(!p.ReleaseEvade(1));
        // the pause's safety never lifts it (its owner does), and pausing does not touch it
        p.HoldEvade(2);
        p.Set(2);
        CHECK(p.Update(5000, 1000) && !p.Paused() && p.EvadeHeld());
        CHECK(p.Clear(2) == false && p.EvadeHeld());
        // Reset lifts both
        p.Set(1);
        p.Reset();
        CHECK(!p.Paused() && !p.EvadeHeld());
    }

    void TestGuardSource()
    {
        std::string const cpp = ReadFile(KitDir() / "ArenaGuard.cpp");
        std::string const h = ReadFile(KitDir() / "ArenaGuard.h");
        CHECK(!cpp.empty() && !h.empty());

        // Update: the pause branch comes before the leash, the nobody-inside evade, the grips and the switch.
        std::string const update = Body(cpp, "bool ArenaGuard::Update(Creature* boss, uint32 diff)");
        std::size_t const paused = update.find("if (_pause.Paused())");
        CHECK(paused != std::string::npos);
        for (char const* later : { "if (_options.evadeWhenBossOff", "if (_options.evadeNoTargetInsideMs)",
            "else if (_options.gripBack)", "UpdateSwitch(boss);", "UpdateHold(boss);" })
        {
            std::size_t const at = update.find(later);
            CHECK(at != std::string::npos && at > paused);
        }
        CHECK(update.find("return UpdatePaused(boss, elapsed);") != std::string::npos);

        // The paused tick: no grips, no switch, no leash; the hold and the no-players check by option.
        std::string const tick = Body(cpp, "bool ArenaGuard::UpdatePaused(Creature* boss, uint32 elapsed)");
        CHECK(!tick.empty());
        CHECK(tick.find("_options.pauseKeepsNoPlayers && _options.evadeNoPlayersMs") != std::string::npos);
        CHECK(tick.find("if (_options.pauseKeepsHold)") != std::string::npos);
        for (char const* never : { "Grip(", "UpdateSwitch", "_leash", "evadeNoTargetInsideMs", "PullGrip" })
            CHECK(tick.find(never) == std::string::npos);

        // Resume starts every grace over; Pause drops the guard's own switch fixate.
        std::string const restart = Body(cpp, "void ArenaGuard::Restart()");
        for (char const* reset : { "_grip.Clear();", "_leash.Reset();", "_emptyMs = 0;", "_noPlayers.Reset();" })
            CHECK(restart.find(reset) != std::string::npos);
        CHECK(Body(cpp, "void ArenaGuard::Resume(").find("Restart();") != std::string::npos);
        CHECK(Body(cpp, "void ArenaGuard::Pause(").find("threat.ClearFixate();") != std::string::npos);

        // Reset and Configure lift every pause; Engage grips nobody while paused.
        CHECK(Body(cpp, "void ArenaGuard::Reset()").find("_pause.Reset();") != std::string::npos);
        CHECK(Body(cpp, "void ArenaGuard::Configure(").find("_pause.Reset();") != std::string::npos);
        std::string const engage = Body(cpp, "void ArenaGuard::Engage(Creature* boss)");
        CHECK(engage.find("_pause.Paused()") != std::string::npos
            && engage.find("_pause.Paused()") < engage.find("PullGrip(boss);"));

        // The options default to the old behavior plus a pause that keeps the hold and the wipe check.
        CHECK(h.find("bool pauseKeepsHold = true;") != std::string::npos);
        CHECK(h.find("bool pauseKeepsNoPlayers = true;") != std::string::npos);
        CHECK(h.find("uint32 pauseMaxMs = 0;") != std::string::npos);
        CHECK(h.find("uint32 constexpr kGuardPauseClimb = 1u << 1;") != std::string::npos);

        // F-1a (user #56 C): the evade hold keeps the nobody-inside count at 0; its release starts the grace over
        std::size_t const empty = update.find("_emptyMs = anyInside || heldByZone || _pause.EvadeHeld() ? 0");
        CHECK(empty != std::string::npos && empty > update.find("if (_options.evadeNoTargetInsideMs)"));
        std::string const release = Body(cpp, "void ArenaGuard::ReleaseNoTargetEvade(");
        CHECK(release.find("_pause.ReleaseEvade(reason)") != std::string::npos
            && release.find("_emptyMs = 0;") != std::string::npos);
        CHECK(Body(cpp, "void ArenaGuard::HoldNoTargetEvade(").find("_pause.HoldEvade(reason)") != std::string::npos);
    }
}

int main()
{
    TestReasons();
    TestSafety();
    TestEvadeHold();
    TestGuardSource();
    return Report("kit_arena_pause_test");
}
