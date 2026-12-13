// Host tests for TutenkashLogic.h and boss_tutenkash_rework.cpp (D2, Tuten'kash; the stub WP-S0 pre-wired, handoff
// section 3.2): the spell slice and the tag block (G1's numbers), the entry and the key, the health against the
// HealthModifier, the spec's numbers, the pure rules (the touch, the fray, the Pounce chain, the fan, the feeding, the
// Spin stagger, the tugger and the F32 meet pick) and the source rules (NoAssist before UpdateVictim in the boss and
// both adds, the arena guard, the registrations, the cleanup).
#include "../src/RazorfenDowns/TutenkashLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Tutenkash;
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
        CHECK(kSpellSlice.first == 221700 && kSpellSlice.last == 221759);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1080 && kTagBlock.last == 1099);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsTutenkash.first == kTagBlock.first && R::kDrillTagsTutenkash.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_TUTENKASH && kSlot == 0);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 7355);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior37) * double(R::HealthModifier::kTutenkash) - 1e-6);
        CHECK(built >= double(R::Health::kTutenkash.normal));
        CHECK(built <= double(R::Health::kTutenkash.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kTutenkash.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kTutenkash.heroic);
    }

    void TestIds()
    {
        CHECK(SPELL_STRAND == 221700);          // the GM smoke step's <STRAND_SPELL> (GM-TASKS (c) 1b)
        CHECK(SPELL_VIRULENT == 221712);
        CHECK(kSpellsUsed == 13);
        // G1's numbers (MechanicDrill.h kRfdTagTk*)
        CHECK(TAG_STRAND == 1080 && TAG_STRAND_H == 1081 && TAG_BAIT == 1082 && TAG_BAIT_JUDGE == 1083);
        CHECK(TAG_POUNCE == 1084 && TAG_SPRAY == 1085 && TAG_FAN == 1086 && TAG_SPIN == 1087);
        CHECK(TAG_BODY == 1088 && TAG_MEET == 1089 && TAG_FLOOD == 1090 && TAG_POUNCE_TUGGER == 1091);
    }

    void TestSpecNumbers()
    {
        CHECK(Tune::kStrandFirstMs.normal == 10000 && Tune::kStrandFirstMs.heroic == 12000);
        CHECK(Tune::kStrandEveryMs.normal == 20000 && Tune::kStrandEveryMs.heroic == 12000);
        CHECK(Tune::kStrandWarnMs >= Tune::kWarnFloorMs && Tune::kPounceWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kSprayWarnMs >= Tune::kWarnFloorMs && Tune::kFanWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kFanWarnMs > Tune::kSprayRootMs);         // the rooted are free before the fan is live
        CHECK(Tune::kStrandWidthYd == 2.f && Tune::kPounceRadiusYd == 5.f && Tune::kSnapYd == 5.f);
        CHECK(Tune::kStrandCap.normal == 5 && Tune::kStrandCap.heroic == 0);
        CHECK(Tune::kPouncePct.normal == 30.f && Tune::kPouncePct.heroic == 50.f && Tune::kPounceTuggerPctH == 50.f);
        CHECK(Tune::kCurseCap.normal == 3 && Tune::kCurseCap.heroic == 255 && Tune::kCursePctPerStack == 10);
        CHECK(Tune::kSprayPct.normal == 30.f && Tune::kSprayPct.heroic == 50.f && Tune::kSprayLengthYd == 20.f);
        CHECK(Tune::kFanCount.normal == 3 && Tune::kFanCount.heroic == 5 && Tune::kFanLengthYd == 20.f);
        CHECK(Tune::kReavers.normal == 2 && Tune::kReavers.heroic == 3 && Tune::kReaverHealthPct == 60.f);
        CHECK(Tune::kSpinEveryMs == 10000 && Tune::kSpinCastMs == 3000 && Tune::kSpinStaggerMs == 3000);
        CHECK(Tune::kPoisonChancePct == 15 && Tune::kPoisonHundredthsPerTick == 100 && Tune::kPoisonMs == 30000);
        CHECK(Tune::kFiendHealth.normal == 1500 && Tune::kFiendHealth.heroic == 3000);    // HANDOFF 10: D2 Q3 B
        CHECK(Tune::kReaverHealth.normal == 4000 && Tune::kReaverHealth.heroic == 20000);
        CHECK(Tune::kBaitMinStrands.normal == 3 && Tune::kBaitMinStrands.heroic == 2);
        CHECK(Tune::kMeetReachYd == 5.f && Tune::kMeetClearYd == 10.f);
    }

    void TestTouch()
    {
        Segment const s{ Vec2{ 0.f, 0.f }, Vec2{ 20.f, 0.f } };
        CHECK(Touches(s, Vec2{ 5.f, 0.5f }, Vec2{ 5.f, 0.5f }, 1.f));      // standing on it
        CHECK(!Touches(s, Vec2{ 5.f, 3.f }, Vec2{ 5.f, 3.f }, 1.f));       // beside it
        CHECK(Touches(s, Vec2{ 5.f, 5.f }, Vec2{ 5.f, -5.f }, 1.f));       // ran across it between two polls
        CHECK(!Touches(s, Vec2{ 25.f, 5.f }, Vec2{ 25.f, -5.f }, 1.f));    // past its end
        CHECK(std::fabs(HeightAt(s, 40.f, 50.f, Vec2{ 10.f, 3.f }) - 45.f) < 0.01f);
        Vec2 const n = NearestOn(s, Vec2{ 7.f, 9.f });
        CHECK(std::fabs(n.x - 7.f) < 0.01f && std::fabs(n.y) < 0.01f);
        Vec2 const end = NearestOn(s, Vec2{ -9.f, 2.f });
        CHECK(std::fabs(end.x) < 0.01f);
        // R-1-A M4: where the sweep starts. A run and a charge sweep; no last spot (new, or dead at the last poll) or a
        // teleport-long step is a point check, so a resurrection across a strand is no touch.
        Vec2 const here{ 5.f, -5.f };
        Vec2 const from = SweepFrom(Vec2{ 5.f, 5.f }, here);
        CHECK(from.x == 5.f && from.y == 5.f && Touches(s, from, here, 1.f));
        Vec2 const charged = SweepFrom(Vec2{ 5.f, 20.f }, here);              // 25 yd: a charge
        CHECK(charged.y == 20.f);
        Vec2 const fresh = SweepFrom(std::nullopt, here);
        CHECK(fresh.y == -5.f && !Touches(s, fresh, here, 1.f));
        Vec2 const ported = SweepFrom(Vec2{ 5.f, 40.f }, here);               // 45 yd: a teleport
        CHECK(ported.y == -5.f && !Touches(s, ported, here, 1.f));
        CHECK(Tune::kTouchMaxStepYd == 30.f);
    }

    void TestFrayAndChain()
    {
        CHECK(FrayCount(4, 5) == 0);
        CHECK(FrayCount(5, 5) == 1);
        CHECK(FrayCount(7, 5) == 3);
        CHECK(FrayCount(60, 0) == 0);                       // heroic: no cap
        CHECK(PounceWarnMs(10000, 0, 2000, 1000) == 2000);
        CHECK(PounceWarnMs(10000, 11500, 2000, 1000) == 2500);  // queued: 1 s after the last landing
        CHECK(PounceWarnMs(10000, 11000, 2000, 1000) == 2000);
    }

    void TestFanFeedSpin()
    {
        std::vector<float> const three = FanBearings(1.f, 3, 40.f);
        CHECK(three.size() == 3);
        CHECK(std::fabs(three[1] - 1.f) < 1e-4f);
        CHECK(std::fabs((three[2] - three[0]) - 40.f * DungeonKit::kPi / 180.f) < 1e-4f);
        CHECK(FanBearings(0.f, 5, 48.f).size() == 5);
        CHECK(FanBearings(0.f, 1, 48.f).size() == 1);
        CHECK(FiendsFor(0, false, 0) == 0);
        CHECK(FiendsFor(3, false, 0) == 2);                 // 1 per 2 rounded up
        CHECK(FiendsFor(2, true, 0) == 2);                  // 1 per strand
        CHECK(FiendsFor(5, true, 0) == 3);                  // heroic: at most 3 a round (HANDOFF 10: D2 Q3 D)
        CHECK(FiendsFor(30, true, 0) == 3 && Tune::kFiendsPerRoundMax.heroic == 3);
        CHECK(FiendsFor(30, false, 0) == Tune::kFiendsPerRoundMax.normal);
        CHECK(FiendsFor(5, false, 0) == 3);                 // normal: the cap of 5 strands gives at most 3
        CHECK(FiendsFor(5, true, 18) == 2);                 // the alive ceiling
        CHECK(FiendsFor(5, true, 25) == 0);
        CHECK(FirstSpinMs(0, false) == 10000 && FirstSpinMs(2, false) == 10000);
        CHECK(FirstSpinMs(0, true) == 10000 && FirstSpinMs(1, true) == 13000 && FirstSpinMs(2, true) == 16000);
    }

    void TestTugger()
    {
        TuggerCandidate tank{ true, true, false, true, false, 0 };
        TuggerCandidate healer{ true, false, true, false, false, 0 };
        TuggerCandidate melee{ true, false, false, true, false, 0 };
        TuggerCandidate ranged2{ true, false, false, false, false, 2 };
        TuggerCandidate ranged1{ true, false, false, false, false, 1 };
        TuggerCandidate human{ false, false, false, false, false, 0 };
        TuggerCandidate held{ true, false, false, false, true, 0 };
        CHECK(PickTugger({ tank, healer, human }) == std::nullopt);
        CHECK(PickTugger({ tank, melee }) == std::optional<std::size_t>(1));
        CHECK(PickTugger({ melee, ranged2, ranged1 }) == std::optional<std::size_t>(2));   // ranged, fewest stacks
        CHECK(PickTugger({ held, melee }) == std::optional<std::size_t>(1));
    }

    void TestMeet()
    {
        // Three strands through (10, 10): an X and a horizontal; a fourth far off.
        std::vector<Segment> const strands{
            { Vec2{ 0.f, 0.f }, Vec2{ 20.f, 20.f } },
            { Vec2{ 0.f, 20.f }, Vec2{ 20.f, 0.f } },
            { Vec2{ 0.f, 10.f }, Vec2{ 20.f, 10.f } },
            { Vec2{ 40.f, 0.f }, Vec2{ 40.f, 20.f } },
        };
        auto const pick = PickMeet(strands, { Vec2{ 40.f, 40.f } });
        CHECK(pick.has_value());
        CHECK(pick && pick->score == 3 && !pick->fallback);
        CHECK(pick && std::fabs(pick->at.x - 10.f) < 0.5f && std::fabs(pick->at.y - 10.f) < 0.5f);
        CHECK(pick && pick->strands.size() == 3);
        // A player on the crossing: the best point keeping 10 yd, else the fallback.
        auto const crowded = PickMeet(strands, { Vec2{ 10.f, 10.f } });
        CHECK(crowded.has_value());
        CHECK(crowded && (crowded->fallback || crowded->clearance >= Tune::kMeetClearYd));
        // A fan meets at its apex.
        std::vector<Segment> const fan{
            { Vec2{ 0.f, 0.f }, Vec2{ 20.f, -7.f } },
            { Vec2{ 0.f, 0.f }, Vec2{ 20.f, 0.f } },
            { Vec2{ 0.f, 0.f }, Vec2{ 20.f, 7.f } },
        };
        auto const apex = PickMeet(fan, {});
        CHECK(apex && apex->score == 3);
        CHECK(!PickMeet({}, {}).has_value());
        std::vector<std::size_t> const snapped = SnappedBy(strands, Vec2{ 10.f, 10.f }, 5.f);
        CHECK(snapped.size() == 3);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_tutenkash_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_tutenkash_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_tutenkash_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_TUTENKASH), LeashOptions(kKey))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_tutenkash_rework()"));
        // The adds: NoAssist before UpdateVictim, their registrations (bound by tutenkash.py).
        for (char const* add : { "struct npc_tomb_fiend_rework : public", "struct npc_tomb_reaver_rework : public" })
        {
            std::size_t const at = text.find("void UpdateAI(", text.find(add));
            std::size_t const assist = text.find("RazorfenDownsRework::NoAssist(me);", at);
            std::size_t const vic = text.find("UpdateVictim()", at);
            CHECK(at != std::string::npos && assist != std::string::npos && vic != std::string::npos && assist < vic);
        }
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_tomb_fiend_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_tomb_reaver_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        // The strand look, the kick, the cures, the cleanup (RB-1) and the bait.
        CHECK(Has(text, "anchorA->CastSpell(anchorB, SPELL_STRAND, true)"));
        CHECK(Has(text, ".Crossable()"));
        CHECK(Has(text, "d.interrupts.emplace_back(NPC_TOMB_REAVER, SPELL_SPIN"));
        CHECK(Has(text, "d.dispels.emplace_back(CurseSpell()"));
        CHECK(Has(text, "d.dispels.emplace_back(SPELL_VIRULENT"));
        CHECK(Has(text, "RazorfenDownsKit::CarriedDrop(me, tugger, spec)"));
        CHECK(Has(text, "_anchors.DespawnAll(me)"));
        CHECK(!Has(text, "3942"));                          // never the stock Pounce look (V)
        // R-1-A N1: the Reaver reads its Spin bar every tick, before the UpdateVictim gate (rule 86).
        std::size_t const reaver = text.find("void UpdateAI(", text.find("struct npc_tomb_reaver_rework : public"));
        std::size_t const check = text.find("_bars.Check(me)", reaver);
        CHECK(check != std::string::npos && check < text.find("UpdateVictim()", reaver));
        // R-1-A M4: the swept touch starts at SweepFrom, and the last spots are only this poll's living players.
        CHECK(Has(text, "SweepFrom(it != _lastPos.end()"));
        CHECK(Has(text, "_lastPos = std::move(seen);"));
    }

    // HANDOFF section 10 #14 A: the fight in the room west of the gong; the 60% Reavers land beside his spot, in it.
    void TestRoom()
    {
        namespace R = RazorfenDownsRework;
        DungeonKit::Arena const room = R::TutenkashArena();
        CHECK(room.Contains(R::kWebFightSpot.XY(), R::kWebFightSpot.z));
        CHECK(std::fabs(R::kWebFightSpot.x - 2517.68f) < 0.01f && std::fabs(R::kWebFightSpot.y - 859.25f) < 0.01f);
        CHECK(!room.Contains(R::kGong.XY(), R::kGong.z));
        CHECK(!room.Contains(Vec2{ 2543.f, 909.f }, 46.3f));               // the web cavern spot is out of it
        std::string const text = ReadFile(SourceDir() / "boss_tutenkash_rework.cpp");
        std::size_t at = text.find("Position const kReaverSpots[] =");
        std::size_t const end = text.find("};", at);
        CHECK(at != std::string::npos && end != std::string::npos);
        std::uint32_t spots = 0;
        while ((at = text.find("{ ", at + 1)) != std::string::npos && at < end)
        {
            float x = 0.f;
            float y = 0.f;
            float z = 0.f;
            CHECK(std::sscanf(text.c_str() + at, "{ %ff, %ff, %ff", &x, &y, &z) == 3);
            CHECK(room.Contains(Vec2{ x, y }, z));
            CHECK(std::hypot(x - R::kWebFightSpot.x, y - R::kWebFightSpot.y) <= 5.f);
            ++spots;
        }
        CHECK(spots == 3);
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestIds();
    TestSpecNumbers();
    TestTouch();
    TestFrayAndChain();
    TestFanFeedSpin();
    TestTugger();
    TestMeet();
    TestSource();
    TestRoom();
    return Report("razorfen_downs_tutenkash_test");
}
